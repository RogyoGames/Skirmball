// One discovery index serves every medium; versions keep their original identities.
export class AssetOrganisation {
    constructor(catalog, categoryName) {
        this.labels = catalog.organisation?.labels || {};
        this.categoryName = categoryName;
        this.records = new Map();
        for (const entry of catalog.entries) {
            const path = entry.organisation?.path || [entry.family];
            const tags = entry.organisation?.tags || [];
            const text = [entry.id, entry.name, ...path, ...tags, ...path.map(id => this.label(id)), ...tags.map(id => this.label(id))].join(' ');
            this.records.set(entry.key, {path, tags, text: AssetOrganisation.normalize(text)});
        }
    }

    static normalize(text) { return String(text || '').normalize('NFD').replace(/[\u0300-\u036f]/g, '').toLocaleLowerCase('fr').trim(); }
    label(id) { return this.labels[id] || this.categoryName(id); }
    record(entry) {
        const cached = this.records.get(entry.key);
        if (cached) return cached;
        const path = entry.organisation?.path || [entry.family], tags = entry.organisation?.tags || [];
        return {path, tags, text: AssetOrganisation.normalize([entry.name, entry.id, ...path, ...tags, ...path.map(id => this.label(id)), ...tags.map(id => this.label(id))].join(' '))};
    }

    matches(entry, {path = [], tag = '', source = '', query = ''} = {}) {
        const record = this.record(entry);
        return path.every((id, index) => record.path[index] === id) && (!tag || record.tags.includes(tag)) &&
            (!source || (source === 'proposal') === (entry.source === 'proposal')) &&
            AssetOrganisation.normalize(query).split(/\s+/).every(word => record.text.includes(word));
    }

    assets(entries) { return [...new Map(entries.map(entry => [entry.id, entry])).values()].sort((a, b) => a.name.localeCompare(b.name, 'fr')); }
}
