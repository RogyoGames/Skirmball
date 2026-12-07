import {element} from './api.js';
import {ChoiceRail} from './ChoiceRail.js';
import {AssetBrowseFilters} from './AssetBrowseFilters.js';
import {reviewIcon,reviewButton} from './ReviewIcons.js';
import {framePreview} from './SpriteFrame.js';

// The retained rail selector targets one pane and shows delivered sprite thumbnails.
export class AssetSelector {
    constructor(page) {
        this.page = page;
        this.app = page.app;
        this.dialog = element('dialog','asset-selector');
        this.dialog.id = 'asset-selector-' + crypto.randomUUID();
        this.dialog.ariaLabel = 'Sélectionner un asset';
        this.dialog.innerHTML = '<header><h2>Sélectionner un asset <span class="selector-target"></span></h2>' +
            '<input type="search" placeholder="Rechercher" aria-label="Rechercher un asset">' +
            '<button class="selector-close" aria-label="Fermer le sélecteur">' + reviewIcon('close') +
            '</button></header><div class="selector-filters"></div><div class="selector-rows"></div>';
        page.host.append(this.dialog);
        this.rows = this.dialog.querySelector('.selector-rows');
        this.search = this.dialog.querySelector('input');
        this.search.oninput = () => this.render();
        this.filters = new AssetBrowseFilters(this.app,this.dialog.querySelector('.selector-filters'),() => this.render());
        this.dialog.querySelector('.selector-close').onclick = () => this.close();
        this.dialog.oncancel = event => { event.preventDefault(); this.close(); };
        this.dialog.onpointerdown = event => { if (event.target === this.dialog) this.close(); };
        this.dialog.addEventListener('keydown',event => {
            if (event.key === 'Escape') { event.stopPropagation(); event.preventDefault(); this.close(); }
        });
        this.resize = new ResizeObserver(() => this.updateRows());
        this.resize.observe(this.rows);
    }

    open(cell) {
        if (this.page.busy() || this.page.suspended) return;
        this.page.activate(cell);
        cell.sourceMenu.close();
        this.cell = cell;
        cell.root.querySelector('.asset-selector-toggle').setAttribute('aria-expanded','true');
        this.search.value = '';
        if (this.family === undefined) this.family = cell.entry?.family || '';
        this.dialog.showModal();
        this.render();
        this.search.focus({preventScroll:true});
    }

    close() {
        if (!this.dialog.open) return;
        this.dialog.close();
        this.cell?.root.querySelector('.asset-selector-toggle')?.setAttribute('aria-expanded','false');
        this.cell?.root.querySelector('.asset-selector-toggle')?.focus({preventScroll:true});
    }

    choose(entry,config = this.app.catalog.configuration(entry,this.cell.configuration),frameId) {
        if (this.page.busy() || !this.dialog.open) return;
        this.cell.select(entry,config,frameId);
        this.render();
    }

    source(id) {
        const all = this.app.catalog.sprites.filter(entry => entry.id === id);
        const filtered = this.filters.filter(all),versions = filtered.length ? filtered : all;
        return versions.find(entry => entry.key === this.cell.entry?.key) ||
            versions.find(entry => entry.source === 'bank') || versions[0];
    }

    render() {
        if (!this.cell || this.cell.disposed) { this.close(); return; }
        const focus = this.rows.contains(document.activeElement) ? {
            rail:document.activeElement.closest('.shelf-rail')?.ariaLabel,id:document.activeElement.dataset.id} : null;
        const positions = new Map([...this.rows.querySelectorAll('.shelf-rail')].map(rail => [rail.ariaLabel,rail.scrollLeft]));
        this.rows.replaceChildren();
        const catalog = this.app.catalog,entry = this.cell.entry,config = this.cell.configuration;
        this.dialog.querySelector('.selector-target').textContent = '· Vue ' + this.cell.number;
        const candidates = catalog.sprites.filter(item => !this.family || item.family === this.family);
        this.filters.render(candidates);
        this.row('Type d’asset',['',...new Set(catalog.sprites.map(item => item.family))].map(family => ({
            id:family,label:family ? catalog.familyName(family) : 'Tous',
            action:() => { this.family = family; this.filters.reset(); this.render(); }})),this.family);
        const assets = catalog.organisation.assets(this.filters.filter(candidates,this.search.value));
        this.row('Assets',this.filters.page(assets,entry?.id).map(asset => {
            const source = this.source(asset.id);
            return {id:asset.id,label:asset.name,entry:source,config:catalog.configuration(source,config),
                action:() => this.choose(source)};
        }),entry?.id);
        this.filters.more(this.rows,assets.length,() => this.render());
        if (entry) {
            this.row('Version',catalog.sprites.filter(item => item.id === entry.id).map(source => ({
                id:source.key,label:catalog.versionLabel(source),entry:source,config:catalog.configuration(source,config),
                proposal:source.source === 'proposal',action:() => this.choose(source)})),entry.key);
            const variants = [...new Set(entry.configurations.map(item => item.variant))];
            if (variants.length > 1) this.row('Variantes',variants.map(variant => {
                const next = entry.configurations.find(item => item.variant === variant && item.color === config.color) ||
                    entry.configurations.find(item => item.variant === variant);
                return {id:variant,label:variant,entry,config:next,action:() => this.choose(entry,next)};
            }),config.variant);
            const colors = entry.configurations.filter(item => item.variant === config.variant);
            if (colors.length > 1) this.row('Couleurs',colors.map(next => ({id:next.color,label:next.color,entry,
                config:next,action:() => this.choose(entry,next)})),config.color);
            if (config.frames.length > 1) this.row('Images',config.frames.map(frame => ({id:frame.id,label:frame.id,
                entry,config,frame,action:() => this.choose(entry,config,frame.id)})),this.cell.frameId);
        }
        for (const rail of this.rows.querySelectorAll('.shelf-rail')) {
            rail.scrollLeft = positions.get(rail.ariaLabel) || 0;
            if (focus?.rail === rail.ariaLabel) [...rail.children].find(button => button.dataset.id === focus.id)?.focus({preventScroll:true});
        }
        requestAnimationFrame(() => this.updateRows());
    }

    row(label,options,selected) {
        const row = element('div','shelf-row'), heading = element('div','shelf-row-heading');
        heading.append(element('h3','',label));
        const controls = element('div','shelf-scroll-actions');
        controls.innerHTML = reviewButton('left',label + ' précédents','shelf-previous') +
            reviewButton('right',label + ' suivants','shelf-next');
        heading.append(controls);
        const rail = element('div','shelf-rail'); rail.setAttribute('role','group'); rail.ariaLabel = label;
        if (!options.length) rail.append(element('span','catalog-empty','Aucun asset trouvé.'));
        for (const item of options) {
            const button = element('button',item.entry ? 'shelf-thumbnail' : 'catalog-type');
            button.dataset.id = String(item.id ?? '');
            button.setAttribute('aria-pressed',String(item.id === selected));
            button.title = item.label;
            if (item.entry) {
                const picture = element('span','thumbnail-picture'); picture.innerHTML = reviewIcon('mesh');
                const frame = item.frame || item.config?.frames[0];
                if (frame) {
                    const image = element('img'); image.alt = ''; image.loading = 'lazy';
                    image.onload = () => { image.classList.add('ready'); picture.classList.add('has-image'); };
                    framePreview(this.app.api,frame).then(url => { if (picture.isConnected) image.src = url; }).catch(() => {});
                    picture.append(image);
                }
                button.append(picture);
            }
            button.append(element('span','thumbnail-name',item.label));
            if (item.proposal) button.classList.add('proposal-version');
            button.onclick = item.action;
            rail.append(button);
        }
        row.append(heading,rail); this.rows.append(row);
        controls.querySelector('.shelf-previous').onclick = () => rail.scrollBy({left:-rail.clientWidth*.75,behavior:'smooth'});
        controls.querySelector('.shelf-next').onclick = () => rail.scrollBy({left:rail.clientWidth*.75,behavior:'smooth'});
        ChoiceRail.bind(rail);
        rail.onscroll = () => this.updateRows();
    }

    updateRows() {
        if (!this.dialog.open) return;
        for (const row of this.rows.querySelectorAll(':scope > .shelf-row')) {
            const rail = row.querySelector('.shelf-rail'),controls = row.querySelector('.shelf-scroll-actions');
            controls.hidden = rail.scrollWidth <= rail.clientWidth + 2;
            controls.querySelector('.shelf-previous').disabled = rail.scrollLeft <= 2;
            controls.querySelector('.shelf-next').disabled = rail.scrollLeft + rail.clientWidth >= rail.scrollWidth - 2;
        }
    }

    refresh() { if (this.dialog.open) this.render(); }
    dispose() { this.close(); this.resize.disconnect(); this.dialog.remove(); }
}
