import {ReviewWorkspace} from './ReviewWorkspace.js';
import {ReviewPane} from './ReviewPane.js';
import {AssetSelector} from './AssetSelector.js';

// The sprite workspace owns panes, linked framing and one independently frozen multi-view note.
export class SpriteWorkspace {
    constructor(app) {
        this.app = app;
        this.host = document.createElement('div');
        this.cells = [];
        this.linked = false;
        this.saving = false;
        this.mode = 'navigate';
        this.shape = 'free';
        this.workspace = new ReviewWorkspace(this);
        this.selector = new AssetSelector(this);
        this.add();
    }

    busy() {
        return this.saving || this.cells.some(cell => cell.viewer.frozen || cell.inspector.detail);
    }

    canBrowse() {
        return !this.saving && !this.cells.some(cell => cell.viewer.stroke || cell.inspector.detail);
    }

    add(key = this.active?.entry?.key, source = this.active) {
        if (this.busy() && !this.canBrowse()) return;
        const cell = new ReviewPane(this);
        this.cells.push(cell);
        this.host.querySelector('.views').append(cell.root);
        this.workspace.register(cell);
        this.activate(cell);
        const entry = this.app.catalog.get(key) || this.app.catalog.sprites[0];
        if (source) cell.initialFraming = source.viewer.framing();
        if (entry) cell.select(entry, source?.configuration, source?.frameId);
        this.workspace.layout();
    }

    remove(cell) {
        if (this.busy() || this.cells.length < 2) return;
        const index = this.cells.indexOf(cell);
        this.cells.splice(index, 1);
        cell.dispose();
        cell.root.remove();
        if (this.active === cell) this.active = this.cells[Math.min(index, this.cells.length - 1)];
        this.activate(this.active);
    }

    activate(cell) {
        if (this.saving) return;
        this.active = cell;
        this.workspace.layout();
    }

    cameraChanged(cell) {
        if (!this.linked) return;
        for (const other of this.cells) if (other !== cell && !other.viewer.frozen)
            other.viewer.setFraming(cell.viewer.framing());
    }

    setMode(mode, shape = this.shape) {
        if (this.saving || this.cells.some(cell => cell.inspector.detail)) return;
        this.mode = mode;
        this.shape = shape;
        for (const cell of this.cells) cell.applyTool(mode, shape);
    }

    changed(cell, kind) {
        if(kind==='freeze'){
            cell.playback.pause();
            for(const pane of this.cells)pane.sourceMenu.updateLocks();
        }
        if (kind === 'view') this.cameraChanged(cell);
        if (kind !== 'stroke') return;
        if (cell.viewer.strokes.length && !this.owner) this.owner = cell;
        this.syncDraft();
    }

    syncDraft() {
        const participants = this.cells.filter(cell => cell.viewer.strokes.length);
        if (!participants.length) this.owner = null;
        if (this.owner) this.owner.inspector.showDraft(participants.length);
        for (const cell of this.cells) {
            cell.sourceMenu.updateLocks();
            cell.finalize.hidden = !cell.viewer.strokes.length || cell === this.owner && cell.inspector.open;
            cell.finalize.textContent = this.owner ? 'Message · Vue ' + this.owner.number : 'Écrire la remarque';
            cell.cancelDraft.hidden = !cell.viewer.frozen;
            cell.cancelDraft.disabled = this.saving;
        }
        this.workspace.layout();
    }

    cancelDraft() {
        if (this.saving) return;
        this.owner = null;
        for (const cell of this.cells) { cell.viewer.clearStrokes(); cell.inspector.endDraft(); }
        this.syncDraft();
    }

    async saveRemark(text) {
        if (this.saving || !this.owner) return;
        const cells = [this.owner, ...this.cells.filter(cell => cell !== this.owner)]
            .filter(cell => cell.viewer.strokes.length);
        if (!cells.length) return;
        if (cells.length > 32) { this.owner.inspector.error(Error('Une remarque est limitée à 32 vues annotées.')); return; }
        this.saving = true;
        const owner = this.owner;
        owner.inspector.setSaving(true);
        try {
            const views = cells.map(cell => {
                const snapshot = cell.viewer.snapshot();
                return {asset: cell.entry.id, revision: cell.entry.revision, configuration: cell.configuration.id,
                    space_id: cell.entry.space_id, label: 'Vue ' + cell.number,
                    ...snapshot, view: {...snapshot.view, frame: snapshot.view.frame || cell.frameId}};
            });
            const {capture, ...primary} = views[0];
            const result = await this.app.api.write('/api/remarks',
                {...primary, id: crypto.randomUUID(), namespace: this.app.namespace, text, views, version: 0});
            if (!result.saved || !result.version) throw Error('Sauvegarde non confirmée.');
            this.saving = false;
            this.cancelDraft();
            await Promise.all(this.cells.map(cell => cell.inspector.loadNotes()));
        } catch (error) {
            owner.inspector.error(error);
        } finally {
            this.saving = false;
            owner.inspector.setSaving(false);
        }
    }

    refresh() {
        for (const cell of this.cells) {
            const current = cell.entry && this.app.catalog.get(cell.entry.key);
            if (cell.entry && !current) cell.clear();
            if (!cell.entry && this.app.catalog.sprites.length) cell.select(this.app.catalog.sprites[0]);
            else if (current && current.revision !== cell.entry.revision) cell.select(current,cell.configuration,cell.frameId);
            else {cell.sourceMenu.form();cell.playback.refreshEquipment();}
            cell.playback.locks();
        }
        this.selector.refresh();
    }

    suspend() {
        this.suspended = true;
        this.selector.close();
        for (const cell of this.cells) cell.sourceMenu.close();
    }

    resume() { this.suspended = false; this.workspace.layout(); }

    dispose() {
        for (const cell of this.cells) cell.dispose();
        this.selector.dispose();
        this.workspace.dispose();
    }
}
