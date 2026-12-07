import {AssetOrganisation} from './AssetOrganisation.js';

// Presentation identities distinguish a bank asset from proposals of the same source.
export class AssetCatalog {
    constructor() { this.replace([]); }

    replace(entries) {
        this.entries = entries.map(entry => ({...entry, key: entry.id + ':' + (entry.space_id || 'bank'),
            family: entry.id.split('/')[0]}));
        this.organisation = new AssetOrganisation({entries: this.entries}, family => this.familyName(family));
    }

    familyName(id) {
        return {buildings: 'Bâtiments', vehicles: 'Véhicules', characters: 'Personnages', props: 'Objets',
            boats: 'Bateaux', planes: 'Avions', terrain: 'Terrains', effects: 'Effets', audio: 'Audio'}[id] || id;
    }

    get sprites() { return this.entries.filter(entry => entry.kind === 'sprite'); }
    get(key) { return this.entries.find(entry => entry.key === key); }
    assets(family) {
        return this.organisation.assets(this.sprites.filter(entry => !family || entry.family === family));
    }

    source(id, previous) {
        const versions = this.sprites.filter(entry => entry.id === id);
        return versions.find(entry => entry.key === previous?.key) ||
            versions.find(entry => entry.source === 'bank') || versions[0];
    }

    configuration(entry, previous) {
        return entry?.configurations.find(config => config.id === previous?.id) ||
            entry?.configurations.find(config => config.variant === previous?.variant && config.color === previous?.color) ||
            entry?.configurations[0];
    }

    versionLabel(entry) { return entry.source === 'proposal' ? 'Proposition' : 'Banque'; }
}
