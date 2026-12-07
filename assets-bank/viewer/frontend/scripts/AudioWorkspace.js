import {element,option} from './api.js';
import {ViewerNavigation} from './ViewerNavigation.js';
import {reviewIcon} from './ReviewIcons.js';
import {AssetBrowseFilters} from './AssetBrowseFilters.js';
import {AudioListener} from './AudioListener.js';

// Two retained listening benches share the catalogue grammar and one audible playback owner.
export class AudioWorkspace {
    constructor(app) {
        this.app = app;
        this.api = app.api;
        this.host = element('div','catalog-workspace audio-workspace');
        this.host.dataset.activeSide = 'left';
        this.listeners = new Map();
        this.playback = {active:null,activate(listener) {
            if (this.active && this.active !== listener) this.active.pause();
            this.active = listener;
        }};
        this.host.innerHTML = '<header class="catalog-bar application-bar">' + ViewerNavigation.markup('audio') +
            '<label class="catalog-search">' + reviewIcon('search') + '<input type="search" aria-label="Rechercher un son" placeholder="Rechercher"></label>' +
            '<nav class="audio-sides" aria-label="Banc visible"><button data-side="left" aria-pressed="true">A</button><button data-side="right" aria-pressed="false">B</button></nav></header>' +
            '<div class="audio-browse"></div><div class="benches"></div>';
        ViewerNavigation.bind(app,this.host);
        this.filters = new AssetBrowseFilters(app,this.host.querySelector('.audio-browse'),() => this.refresh());
        this.host.querySelector('input[type=search]').oninput = () => this.filter();
        for (const button of this.host.querySelectorAll('.audio-sides button')) button.onclick = () => {
            this.host.dataset.activeSide = button.dataset.side;
            for (const item of this.host.querySelectorAll('.audio-sides button')) item.setAttribute('aria-pressed',String(item === button));
            requestAnimationFrame(() => this.listeners.get(button.dataset.side)?.drawAll());
        };
        for (const [index,side] of ['left','right'].entries()) {
            const pane = element('section','bench'); pane.dataset.side = side;
            pane.ariaLabel = index ? 'Banc droit' : 'Banc gauche';
            pane.innerHTML = '<header class="bench-head"><strong class="bench-letter">'+(index ? 'B' : 'A')+'</strong>' +
                '<select aria-label="Enregistrement du banc '+(index ? 'droit' : 'gauche')+'"></select>' +
                '<label class="bench-volume">'+reviewIcon('audio')+'<input type="range" min="0" max="100" value="65" aria-label="Volume du banc '+(index ? 'droit' : 'gauche')+'"></label></header>' +
                '<p class="summary"></p><p class="status" role="status" hidden></p><div class="models"></div><audio preload="none"></audio>';
            pane.querySelector('select').onchange = () => this.load(pane).catch(app.notify);
            pane.querySelector('input[type=range]').oninput = event => { pane.querySelector('audio').volume = Number(event.target.value)/100; };
            this.host.querySelector('.benches').append(pane);
        }
        this.refresh();
    }

    refresh() {
        const entries = this.app.catalog.entries.filter(entry => entry.kind === 'audio');
        this.filters.render(entries);
        this.options = this.filters.filter(entries).flatMap(entry => entry.configurations.map(config => ({entry,config,key:entry.key+':'+config.id})));
        for (const pane of this.host.querySelectorAll('.bench')) {
            const select = pane.querySelector('select'),previous = select.value;
            select.replaceChildren();
            if (!this.options.length) option(select,'','Aucun enregistrement');
            for (const item of this.options) option(select,item.key,item.entry.name+' · '+item.config.variant+
                (item.entry.source === 'proposal' ? ' · Proposition' : ''));
            select.value = this.options.some(item => item.key === previous) ? previous : this.options[0]?.key || '';
            if (select.value !== pane.loaded || !this.listeners.has(pane.dataset.side)) this.load(pane).catch(this.app.notify);
        }
    }

    async load(pane) {
        const ticket = pane.ticket = (pane.ticket || 0)+1;
        const selection = this.options.find(item => item.key === pane.querySelector('select').value);
        const entry = selection && this.app.catalog.get(selection.entry.key);
        const item = entry ? {entry,config:entry.configurations.find(config => config.id === selection.config.id)} : null;
        this.listeners.get(pane.dataset.side)?.destroy(); this.listeners.delete(pane.dataset.side);
        pane.querySelector('.models').replaceChildren(); pane.loaded = pane.querySelector('select').value;
        if (!item) {
            pane.querySelector('.summary').textContent = '0 assets · 0 enregistrements';
            const status = pane.querySelector('.status'); status.hidden = false; status.textContent = 'Aucun enregistrement publié.';
            return;
        }
        const tracks = item.config.sounds.map(sound => ({id:sound.id,label:sound.id,duration:sound.duration,
            src:this.api.connection.endpoint+sound.url,peaks:null,chapters:[{id:'full',label:sound.id,start:0,end:sound.duration,markers:[]}],
            source:sound,asset:item.entry}));
        const data = {groups:[{id:item.entry.key,name:item.entry.name,color:'#a4d4b8',tracks:tracks.map(track => track.id)}],tracks};
        const listener = new AudioListener(data,pane,this.playback);
        for (const track of tracks) listener.update(track);
        const loop = element('label','bench-loop','Boucle');
        const checkbox = element('input'); checkbox.type = 'checkbox'; checkbox.checked = !!pane.loop;
        listener.audio.loop = !!pane.loop;
        checkbox.onchange = () => { pane.loop = checkbox.checked; listener.audio.loop = pane.loop; };
        loop.append(checkbox); pane.querySelector('.summary').append(loop);
        listener.audio.volume = Number(pane.querySelector('input[type=range]').value)/100;
        this.listeners.set(pane.dataset.side,listener);
        for (const track of tracks) {
            try {
                const response = await this.api.request(track.source.url);
                this.context ||= new AudioContext();
                const audio = await this.context.decodeAudioData(await response.arrayBuffer());
                if (this.disposed || pane.ticket !== ticket) return;
                const bins = Math.min(1024,audio.length);
                track.peaks = Array.from({length:bins},(_,index) => {
                    const start = Math.floor(index/bins*audio.length),end = Math.floor((index+1)/bins*audio.length);
                    let low = 0,high = 0;
                    for (let channel=0;channel<audio.numberOfChannels;channel++) {
                        const samples = audio.getChannelData(channel);
                        for (let i=start;i<end;i++) { low = Math.min(low,samples[i]); high = Math.max(high,samples[i]); }
                    }
                    return [Math.round(low*32767),Math.round(high*32767)];
                });
                listener.drawAll();
            } catch (error) {
                if (pane.ticket === ticket) listener.rows.get(track.id).wave.title = 'Forme d’onde indisponible : '+error.message;
            }
        }
        this.filter();
    }

    filter() {
        const query = this.host.querySelector('input[type=search]').value.toLocaleLowerCase('fr');
        for (const listener of this.listeners.values()) for (const row of listener.rows.values()) {
            row.row.hidden = !(row.track.asset.name+' '+row.track.label+' '+row.track.asset.id).toLocaleLowerCase('fr').includes(query);
        }
    }

    suspend() { for (const listener of this.listeners.values()) { listener.pause(); listener.suspended = true; } }
    resume() {
        this.refresh();
        for (const listener of this.listeners.values()) { listener.suspended = false; listener.drawAll(); }
    }
    dispose() {
        this.disposed = true;
        for (const listener of this.listeners.values()) listener.destroy();
        this.context?.close();
    }
}
