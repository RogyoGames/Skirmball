// Small contextual controls derive their hierarchy from the assets actually available.
export class AssetBrowseFilters {
    constructor(app, host, change) {
        this.app = app;
        this.change = change;
        this.path = [];
        this.tag = '';
        this.source = '';
        this.host = document.createElement('div');
        this.host.className = 'asset-browse-filters';
        this.host.setAttribute('aria-label', 'Classer les assets');
        host.append(this.host);
    }

    reset() { this.path = []; this.tag = ''; this.source = ''; }
    matches(entry, query = '') { return this.app.organisation.matches(entry, {path: this.path, tag: this.tag, source: this.source, query}); }
    filter(entries, query = '') { return entries.filter(entry => this.matches(entry, query)); }

    page(entries, selected = '') {
        const signature = JSON.stringify([entries.map(entry => entry.key || entry.id), this.path, this.tag, this.source]);
        if (signature !== this.pageSignature) { this.limit = 80; this.pageSignature = signature; }
        const result = entries.slice(0, this.limit), current = entries.find(entry => entry.id === selected);
        if (current && !result.includes(current)) result.push(current);
        return result;
    }

    more(host, count, render) {
        if (count <= this.limit) return;
        const button = document.createElement('button'); button.className = 'asset-browse-more'; button.type = 'button';
        button.textContent = 'Afficher la suite (' + Math.min(this.limit, count) + ' / ' + count + ')';
        button.onclick = () => { this.limit += 80; render(); }; host.append(button);
    }

    render(entries) {
        const organisation = this.app.organisation;
        const focused = this.host.contains(document.activeElement) ? document.activeElement.getAttribute('aria-label') : null;
        while (this.path.length && !entries.some(entry => organisation.matches(entry, {path: this.path}))) this.path.pop();
        const tags = [...new Set(entries.filter(entry => organisation.matches(entry, {path: this.path})).flatMap(entry => organisation.record(entry).tags))];
        if (!tags.includes(this.tag)) this.tag = '';
        this.host.replaceChildren();
        const select = (label, values, value, all, change) => {
            const node = document.createElement('select'); node.setAttribute('aria-label', label);
            const option = (id, text) => { const item = document.createElement('option'); item.value = id; item.textContent = text; return item; };
            node.append(option('', all), ...values.sort((a, b) => organisation.label(a).localeCompare(organisation.label(b), 'fr')).map(id => option(id, organisation.label(id))));
            node.value = value;
            node.onchange = () => { change(node.value); this.render(entries); this.change(); };
            this.host.append(node);
        };
        let prefix = [], shown = 0;
        for (let depth = 0; ; depth++) {
            const children = [...new Set(entries.filter(entry => organisation.matches(entry, {path: prefix})).map(entry => organisation.record(entry).path[depth]).filter(Boolean))];
            if (!children.length) break;
            if (children.length === 1 && entries.every(entry => !organisation.matches(entry, {path: prefix}) || organisation.record(entry).path.length > depth)) {
                prefix = [...prefix, children[0]];
                continue;
            }
            const parent = [...prefix], current = this.path[depth] || '';
            select(shown++ === 0 ? 'Famille' : 'Sous-famille ' + depth, children, current, 'Toutes les familles', value => { this.path = value ? [...parent, value] : parent; });
            if (!current) break;
            prefix = [...prefix, current];
        }
        if (tags.length) select('Tag', tags, this.tag, 'Tous les tags', value => { this.tag = value; });
        if (entries.some(entry => entry.source === 'proposal')) {
            const source = document.createElement('select'); source.setAttribute('aria-label', 'Sources');
            for (const [id, text] of [['', 'Banque et propositions'], ['bank', 'Banque'], ['proposal', 'Propositions']]) {
                const option = document.createElement('option'); option.value = id; option.textContent = text; source.append(option);
            }
            source.value = this.source;
            source.onchange = () => { this.source = source.value; this.render(entries); this.change(); };
            this.host.append(source);
        } else this.source = '';
        if (this.path.length || this.tag || this.source) {
            const clear = document.createElement('button'); clear.textContent = 'Réinitialiser'; clear.type = 'button';
            clear.onclick = () => { this.reset(); this.render(entries); this.change(); };
            this.host.append(clear);
        }
        if (focused) [...this.host.children].find(node => node.getAttribute('aria-label') === focused)?.focus({preventScroll: true});
    }
}
