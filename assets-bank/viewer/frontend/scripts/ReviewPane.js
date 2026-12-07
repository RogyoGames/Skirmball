import {element} from './api.js';
import {reviewIcon,reviewButton} from './ReviewIcons.js';
import {SpriteCanvas} from './SpriteCanvas.js';
import {AssetChoices} from './AssetChoices.js';
import {SpriteInspector} from './SpriteInspector.js';
import {SpritePlayback} from './SpritePlayback.js';
import {SpriteDownloads} from './SpriteDownloads.js';

// One pane owns its chosen delivered appearance; the workspace owns layout and a shared note.
export class ReviewPane {
    constructor(page) {
        this.page = page;
        this.app = page.app;
        this.root = element('section', 'model-cell');
        this.root.innerHTML = '<div class="cell-head"><span class="view-number"></span>' +
            '<button class="source-toggle" aria-label="Choisir l’asset de la vue"><span>Aucun asset</span>' + reviewIcon('down') +
            '</button><div class="header-selectors" role="group" aria-label="Asset de la vue"><span class="badge-slot"></span></div>' +
            '<div class="view-actions">' + reviewButton('folder','Sélectionner un asset','asset-selector-toggle') +
            reviewButton('download','Télécharger le sprite','download-sprite') +
            reviewButton('panel','Ouvrir ou replier l’inspecteur','toggle-inspector') +
            reviewButton('expand','Agrandir ou restaurer cette vue','focus-view') +
            reviewButton('close','Supprimer cette vue','remove-view') + '</div></div>' +
            '<div class="cell-body"><div class="stage"><div class="canvas-frame"><canvas class="model-canvas sprite-canvas" tabindex="0" aria-label="Inspection du sprite"></canvas></div>' +
            '<div class="render-controls" role="group" aria-label="Rendu"><div class="render-block"><div class="render-options" role="group" aria-label="Fond">' +
            '<button data-background="light" aria-pressed="true">Clair</button><button data-background="checker" aria-pressed="false">Damier</button><button data-background="dark" aria-pressed="false">Sombre</button></div>' +
            '<select class="render-select" aria-label="Fond"><option value="light">Clair</option><option value="checker">Damier</option><option value="dark">Sombre</option></select></div>' +
            '<div class="render-block"><button class="smoothing" aria-pressed="true">Lissage</button></div></div>' +
            '<div class="cell-tools" role="toolbar" aria-label="Outils de la vue">' + reviewButton('cursor','Manipuler la vue','navigation-mode') +
            '<span class="tool-separator"></span><div class="annotation-tools" role="group" aria-label="Dessin et couleur">' +
            reviewButton('pen','Tracé libre fermé automatiquement','touch-mode') + reviewButton('ellipse','Tracer un cercle ou une ellipse','ellipse-mode') +
            reviewButton('rectangle','Tracer un rectangle','rectangle-mode') + '<input type="color" value="#ffe54d" aria-label="Couleur du contour"></div>' +
            '<span class="tool-separator"></span><div class="camera-tools" role="group" aria-label="Zoom et cadrage">' +
            reviewButton('zoomIn','Zoom avant','zoom-in') + reviewButton('zoomOut','Zoom arrière','zoom-out') +
            reviewButton('isolate','Recentrer la vue (Début)','fit-model') + '</div></div>' +
            '<div class="draft-tools"><button class="finalize" hidden>Écrire la remarque</button><button class="cancel-draft" hidden>Annuler</button></div>' +
            '<div class="cell-error" role="alert" hidden></div><div class="cell-status" role="status"></div></div>' +
            '<div class="inspector-divider" role="separator" aria-label="Largeur de l’inspecteur" aria-orientation="vertical" tabindex="0"></div><aside class="model-inspector"></aside></div>';
        this.canvas = this.root.querySelector('canvas');
        this.status = this.root.querySelector('.cell-status');
        this.finalize = this.root.querySelector('.finalize');
        this.cancelDraft = this.root.querySelector('.cancel-draft');
        this.viewer = new SpriteCanvas(this.canvas, kind => page.changed(this,kind));
        this.inspector = new SpriteInspector(this);
        this.playback = new SpritePlayback(this);
        this.sourceMenu = new AssetChoices(this);
        this.bind();
        this.downloads = new SpriteDownloads(this);
        this.applyTool(page.mode,page.shape);
        this.sourceMenu.form();
    }

    bind() {
        this.root.addEventListener('pointerdown', () => this.page.activate(this));
        this.root.addEventListener('focusin', () => this.page.activate(this));
        this.root.querySelector('.asset-selector-toggle').onclick = () => this.page.selector.open(this);
        this.root.querySelector('.remove-view').onclick = () => this.page.remove(this);
        this.root.querySelector('.focus-view').onclick = () => this.page.workspace.focus(this);
        this.root.querySelector('.toggle-inspector').onclick = () => this.inspector.setOpen(!this.inspector.open);
        this.finalize.onclick = () => {
            const owner = this.page.owner;
            if (!owner) return;
            if (this.page.workspace.focused) this.page.workspace.focused = owner;
            this.page.activate(owner); owner.inspector.setOpen(true); owner.inspector.focusDraft();
        };
        this.cancelDraft.onclick = () => this.page.cancelDraft();
        for (const [selector,mode,shape] of [['.navigation-mode','navigate'],['.touch-mode','draw','free'],
            ['.ellipse-mode','draw','ellipse'],['.rectangle-mode','draw','rectangle']])
            this.root.querySelector(selector).onclick = () => this.page.setMode(mode,shape);
        this.root.querySelector('input[type=color]').oninput = event => { this.viewer.color = event.target.value; };
        this.root.querySelector('.zoom-in').onclick = () => this.viewer.magnify(-250);
        this.root.querySelector('.zoom-out').onclick = () => this.viewer.magnify(250);
        this.root.querySelector('.fit-model').onclick = () => { if (!this.viewer.frozen && !this.inspector.detail) this.viewer.reset(); };
        const background = value => {
            if (this.viewer.frozen || this.inspector.detail) return;
            this.viewer.background = value; this.viewer.draw();
            for (const button of this.root.querySelectorAll('[data-background]'))
                button.setAttribute('aria-pressed',String(button.dataset.background === value));
            this.root.querySelector('.render-select').value = value;
        };
        for (const button of this.root.querySelectorAll('[data-background]')) button.onclick = () => background(button.dataset.background);
        this.root.querySelector('.render-select').onchange = event => background(event.target.value);
        this.root.querySelector('.smoothing').onclick = event => {
            if (this.viewer.frozen || this.inspector.detail) return;
            this.viewer.smoothing = !this.viewer.smoothing;
            event.currentTarget.setAttribute('aria-pressed',String(this.viewer.smoothing)); this.viewer.draw();
        };
    }

    applyTool(mode,shape) {
        this.viewer.annotating = mode === 'draw';
        this.viewer.shape = shape || 'free';
        this.canvas.classList.toggle('drawing-tool',mode === 'draw');
        for (const [selector,active] of [['.navigation-mode',mode === 'navigate'],
            ['.touch-mode',mode === 'draw' && shape === 'free'],['.ellipse-mode',mode === 'draw' && shape === 'ellipse'],
            ['.rectangle-mode',mode === 'draw' && shape === 'rectangle']])
            this.root.querySelector(selector).setAttribute('aria-pressed',String(active));
    }

    async select(entry,previous = this.configuration,frameId = this.frameId) {
        if (this.page.busy() && this.entry) return;
        const framing = this.initialFraming || (this.entry?.id === entry.id ? this.viewer.framing() : null);
        this.initialFraming = null;
        this.entry = entry;
        this.configuration = this.app.catalog.configuration(entry,previous);
        this.frameId = this.configuration.frames.find(frame => frame.id === frameId)?.id || this.configuration.frames[0].id;
        this.sourceMenu.form();
        const ticket = this.ticket = (this.ticket || 0) + 1;
        this.viewer.setImage(null);
        this.frame = null;
        this.loading = true;
        this.status.textContent = 'Chargement…';
        this.updateDownload();
        try {
            await this.playback.select(this.configuration,this.frameId);
            if (this.disposed || ticket !== this.ticket) return;
            if (framing) this.viewer.setFraming(framing);
            this.inspector.showImage();
            await this.inspector.loadNotes();
        } catch (error) { if(ticket===this.ticket)this.playback.error(error); }
        finally {
            if (ticket === this.ticket) { this.loading = false; this.updateDownload(); }
        }
    }

    async choose(configuration,frameId = this.frameId) { return this.select(this.entry,configuration,frameId); }

    clear() {
        this.playback.clear();
        this.ticket = (this.ticket || 0)+1;
        this.entry = this.configuration = this.frame = null;
        this.frameId = null; this.loading = false;
        this.viewer.setImage(null);
        this.status.textContent = 'Cette proposition a été retirée.';
        this.inspector.appearanceOnly = false;
        if (this.inspector.tab === 'notes') this.inspector.showNotes(); else this.inspector.showImage();
        this.sourceMenu.form(); this.updateDownload();
    }

    updateDownload() {
        this.downloads.update();
    }

    async download() {
        if (!this.frame || this.loading || this.page.busy()) return;
        const frame = this.frame, entry = this.entry;
        const link = element('a');
        link.href = this.playback.composition ? this.playback.composition.canvas.toDataURL('image/png') : await this.app.api.mediaUrl(frame.url);
        link.download = entry.id.split('/')[1] + '-' + frame.id + '.png';
        link.click();
    }

    setWorkspaceVisible(visible) {
        this.visible = visible;
        if (visible) { this.viewer.resize(); this.sourceMenu.layout(); }
    }

    dispose() {
        this.disposed = true;
        this.ticket = (this.ticket || 0) + 1;
        this.playback.dispose(); this.viewer.dispose(); this.inspector.dispose(); this.sourceMenu.dispose();
        this.downloads.dispose();
    }
}
