import {bindReviewAction} from './ReviewIcons.js';
import {ReviewSelect} from './ReviewSelect.js';
import {ReviewSearchSelect} from './ReviewSearchSelect.js';
// One view coordinates source selectors and their responsive popup placement.
export class AssetChoices {
    constructor(cell) {
        this.cell = cell;
        this.choices = [];
        this.fields = cell.root.querySelector('.header-selectors');
        this.fields.id = 'choices-' + crypto.randomUUID();
        this.toggleButton = cell.root.querySelector('.source-toggle');
        this.toggleButton.setAttribute('aria-controls', this.fields.id);
        this.toggleButton.setAttribute('aria-expanded', 'false');
        const selector = cell.root.querySelector('.asset-selector-toggle');
        selector.setAttribute('aria-controls', cell.page.selector.dialog.id);
        selector.setAttribute('aria-haspopup', 'dialog');
        selector.setAttribute('aria-expanded', 'false');
        bindReviewAction(this.toggleButton, () => {
            if (cell.page.busy()) return;
            this.closeChoices();
            this.expanded = !this.expanded;
            this.layout();
            if (this.expanded) this.fields.querySelector('button')?.focus({preventScroll: true});
        });
        this.outside = event => {
            if (!this.fields.contains(event.target) && !this.toggleButton.contains(event.target) &&
                !this.choices.some(choice => choice.menu.contains(event.target))) this.close();
        };
        this.escape = event => {
            if (!this.expanded || event.key !== 'Escape') return;
            event.preventDefault();
            event.stopPropagation();
            this.close(true);
        };
        this.onResize = () => this.layout();
        document.addEventListener('pointerdown', this.outside);
        this.fields.addEventListener('keydown', this.escape);
        window.addEventListener('resize', this.onResize);
        window.visualViewport?.addEventListener('resize', this.onResize);
        window.visualViewport?.addEventListener('scroll', this.onResize);
        this.resize = new ResizeObserver(this.onResize);
        this.resize.observe(this.fields);
        this.resize.observe(cell.root);
    }

    form() {
        if (this.cell.disposed) return;
        const focus = this.fields.contains(document.activeElement) ? document.activeElement.getAttribute('aria-label') : null;
        this.choices.forEach(choice => choice.dispose());
        this.choices = [];
        const cell = this.cell, catalog = cell.app.catalog, entry = cell.entry, config = cell.configuration;
        const badge = cell.root.querySelector('.badge-slot') || this.fields.querySelector('.badge-slot');
        this.fields.replaceChildren();
        const families = [...new Set(catalog.sprites.map(item => item.family))];
        this.addChoice(this.fields,'Type',families.length ? families.map(id => [id,catalog.familyName(id)]) : [['','Type']],entry?.family || '',family => {
            const source = catalog.source(catalog.assets(family)[0]?.id,entry);
            if (source) cell.select(source);
        });
        this.assetChoice = new ReviewSearchSelect(this,this.fields,'Asset',catalog.assets(entry?.family).map(item => [item.id,item.name]),
            entry?.id || '',id => {
                const preferred = catalog.source(id,entry);
                const versions = this.assetChoice.filters?.filter(catalog.sprites.filter(item => item.id === id)) || [];
                const source = versions.length && !versions.some(item => item.key === preferred?.key) ? versions[0] : preferred;
                if (source) cell.select(source);
            },
            entry ? catalog.familyName(entry.family) : 'Assets',catalog.sprites.filter(item => !entry || item.family === entry.family));
        this.assetChoice.row.classList.add('header-asset');
        this.assetChoice.row.querySelector('.asset-field').append(badge);
        this.choices.push(this.assetChoice);
        this.assetChoice.setDisabled(!catalog.sprites.length || cell.page.busy());
        badge.replaceChildren();
        if (entry?.source === 'proposal') {
            const label = document.createElement('span'); label.className = 'temporary'; label.textContent = 'Proposition'; badge.append(label);
        }
        if (entry) {
            this.addChoice(this.fields,'Version',catalog.sprites.filter(item => item.id === entry.id).map(item => [item.key,catalog.versionLabel(item),item.source === 'proposal']),
                entry.key,key => cell.select(catalog.get(key)));
            this.addChoice(this.fields,'Variante',[...new Set(entry.configurations.map(item => item.variant))].map(id => [id,id === 'base' ? 'Base' : id]),config.variant,
                variant => cell.choose(entry.configurations.find(item => item.variant === variant && item.color === config.color) || entry.configurations.find(item => item.variant === variant)),true);
            this.addChoice(this.fields,'Couleur',entry.configurations.filter(item => item.variant === config.variant).map(item => [item.id,item.color === 'default' ? 'Référence' : item.color]),config.id,
                id => cell.choose(entry.configurations.find(item => item.id === id)),true);
            if (!config.animations?.length && config.frames.length > 1) this.addChoice(this.fields,'Image',config.frames.map(frame => [frame.id,frame.id]),cell.frameId,
                id => cell.choose(config,id),true);
        }
        if (!catalog.sprites.length) this.assetChoice.button.querySelector('span').textContent = 'Aucun asset';
        this.choices.forEach(choice => choice.setDisabled(!catalog.sprites.length || cell.page.busy()));
        const name = entry ? [entry.name, config.variant === 'base' ? 'Base' : config.variant,
            config.color === 'default' ? 'Référence' : config.color].join(' · ') : 'Choisir un asset';
        this.toggleButton.querySelector('span').textContent = this.toggleButton.title = name;
        this.layout();
        if (focus) {
            let target = this.fields.querySelector('[aria-label="' + CSS.escape(focus) + '"]');
            if (target?.disabled) target = target.closest('[data-choice]')?.querySelector('.choice-trigger,.choose-asset');
            target?.focus({preventScroll:true});
        }
    }

    layout() {
        if (this.cell.disposed) return;
        const compact = getComputedStyle(this.toggleButton).display !== 'none';
        if (compact !== this.fields.classList.contains('source-options')) {
            this.closeChoices();
            this.expanded = false;
        }
        const head = this.cell.root.querySelector('.cell-head');
        const badge = head.querySelector('.badge-slot') || this.fields.querySelector('.badge-slot');
        if (compact) {
            if (badge && badge.parentElement !== head) head.insertBefore(badge, head.querySelector('.view-actions'));
            if (this.fields.parentElement !== this.cell.page.host) this.cell.page.host.append(this.fields);
        } else {
            this.expanded = false;
            this.fields.style.removeProperty('width');
            if (this.fields.parentElement !== head) head.insertBefore(this.fields, head.querySelector('.view-actions'));
            const asset = this.fields.querySelector('.asset-field');
            if (asset && badge && badge.parentElement !== asset) asset.append(badge);
        }
        this.fields.classList.toggle('source-options', compact);
        this.fields.hidden = compact && !this.expanded;
        this.toggleButton.setAttribute('aria-expanded', String(compact && !!this.expanded));
        this.position();
    }

    position() {
        if (this.cell.root.hidden) {
            this.closeChoices();
            this.expanded = false;
            if (this.fields.classList.contains('source-options')) this.fields.hidden = true;
            this.toggleButton.setAttribute('aria-expanded', 'false');
            return;
        }
        if (this.fields.classList.contains('source-options') && !this.fields.hidden) this.positionPanel(this.fields, this.toggleButton);
        for (const choice of this.choices) if (!choice.menu.hidden) this.positionPanel(choice.menu, choice.button);
    }

    addChoice(host, label, values, current, change, stepped = false) {
        const choice = new ReviewSelect(this, host, label, values, current, change, stepped);
        this.choices.push(choice);
        choice.setDisabled(this.cell.page.busy() || !values.length);
    }

    openChoice(choice) {
        if (this.cell.page.busy()) return false;
        this.closeChoices(choice);
        return true;
    }

    closeChoices(except) {
        this.choices.forEach(choice => { if (choice !== except) choice.close(); });
    }

    positionPanel(panel, anchor) {
        const viewport = window.visualViewport;
        const workspace = this.cell.page.host.getBoundingClientRect();
        const left = Math.max(workspace.left, viewport?.offsetLeft || 0) + 8;
        const top = Math.max(workspace.top, viewport?.offsetTop || 0) + 8;
        const right = Math.min(workspace.right, (viewport?.offsetLeft || 0) + (viewport?.width || innerWidth)) - 8;
        const bottom = Math.min(workspace.bottom, (viewport?.offsetTop || 0) + (viewport?.height || innerHeight)) - 8;
        panel.style.setProperty('--source-height', Math.max(0, bottom - top) + 'px');
        panel.style.width = Math.min(336, right - left) + 'px';
        const trigger = anchor.getBoundingClientRect();
        if (panel.classList.contains('choice-menu')) {
            const minimum = panel.getAttribute('aria-label') === 'Version' ? 264 : 160;
            panel.style.width = Math.min(336, Math.max(minimum, trigger.width), right - left) + 'px';
            const below = Math.max(0, bottom - trigger.bottom - 4);
            const above = Math.max(0, trigger.top - top - 4);
            const upwards = panel.scrollHeight > below && above > below;
            panel.style.maxHeight = (upwards ? above : below) + 'px';
            panel.style.left = Math.max(left, Math.min(trigger.left, right - panel.offsetWidth)) + 'px';
            panel.style.top = (upwards ? trigger.top - panel.offsetHeight - 4 : trigger.bottom + 4) + 'px';
            return;
        }
        let desiredTop = trigger.bottom + 4;
        if (panel === this.fields) {
            const rows = this.fields.children.length;
            const below = bottom - trigger.bottom - 4;
            const above = trigger.top - top - 4;
            const upwards = below < rows * 24 + (rows - 1) * 6 + 22 && above > below;
            const available = upwards ? above : below;
            const height = Math.max(22, Math.min(innerWidth <= 600 ? 36 : 26,
                Math.floor((available - 22 - (rows - 1) * 6) / rows) - 2));
            panel.style.setProperty('--choices-control-height', height + 'px');
            if (upwards) desiredTop = trigger.top - panel.offsetHeight - 4;
        }
        panel.style.left = Math.max(left, Math.min(trigger.left, right - panel.offsetWidth)) + 'px';
        panel.style.top = Math.max(top, Math.min(desiredTop, bottom - panel.offsetHeight)) + 'px';
    }

    updateLocks() {
        const locked = this.cell.page.busy();
        this.toggleButton.disabled = locked;
        this.cell.root.querySelector('.asset-selector-toggle').disabled = locked;
        this.choices.forEach(choice => choice.setDisabled(locked || !this.cell.app.catalog.sprites.length));
        this.cell.updateDownload();
        this.cell.playback.locks();
        if (locked) this.close();
        else this.layout();
    }

    close(focus = false) {
        this.closeChoices();
        this.expanded = false;
        this.layout();
        if (focus) this.toggleButton.focus({preventScroll: true});
    }

    dispose() {
        this.choices.forEach(choice => choice.dispose());
        this.resize.disconnect();
        document.removeEventListener('pointerdown', this.outside);
        window.removeEventListener('resize', this.onResize);
        window.visualViewport?.removeEventListener('resize', this.onResize);
        window.visualViewport?.removeEventListener('scroll', this.onResize);
        this.fields.remove();
    }
}
