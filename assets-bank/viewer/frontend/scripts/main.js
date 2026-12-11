import {ViewerApi} from './api.js';
import {AssetCatalog} from './AssetCatalog.js';
import {SpriteWorkspace} from './SpriteWorkspace.js';
import {AudioWorkspace} from './AudioWorkspace.js';
import {LevelEditor} from './LevelEditor.js';
import {StadiumWorkspace} from '../stadium/workspace.js';
import {VestiaireWorkspace} from '../vestiaire/workspace.js';
import {WikiWorkspace} from './WikiWorkspace.js';

// The application retains one workspace per tool and connects the published catalogue.
class ProductionBoard {
    constructor() {
        this.api = new ViewerApi();
        this.catalog = new AssetCatalog();
        this.namespace = new URLSearchParams(location.search).get('automation') === '1' ? 'automation' : 'user';
        this.root = document.querySelector('#app');
        this.pages = new Map();
        this.notify = error => {
            const notice = document.querySelector('#notice');
            notice.textContent = error.message || String(error); notice.hidden = false;
            clearTimeout(this.noticeTimer); this.noticeTimer = setTimeout(() => { notice.hidden = true; },6000);
        };
        window.addEventListener('beforeunload',event => {
            if (this.pages.get('levels')?.dirty || this.pages.get('sprites')?.busy()) { event.preventDefault(); event.returnValue = ''; }
        });
        window.addEventListener('pagehide',() => this.dispose());
    }

    get organisation() { return this.catalog.organisation; }

    async start() {
        await this.api.connect(); await this.refresh();
        this.onRoute = () => {
            if (/^#wiki(?:\/|$)/.test(location.hash)) {
                if (this.active === 'wiki') this.pages.get('wiki').route();
                else this.show('wiki');
            } else if(location.hash.startsWith('#levels/')&&this.active==='levels')this.pages.get('levels').route();
            else this.show(['#audio','#sprites','#stadium','#vestiaire'].includes(location.hash)?location.hash.slice(1):'levels');
        };
        window.addEventListener('hashchange',this.onRoute);
        this.onRoute();
        document.documentElement.dataset.ready = 'true';
        this.timer = setInterval(() => this.refresh().catch(this.notify),15000);
    }

    async refresh() {
        const result = await this.api.json('/api/catalog');
        const signature = JSON.stringify(result.entries,(key,value) =>
            key === 'url' && typeof value === 'string' && value.startsWith('/media/') ? value.split('?')[0] : value);
        if (this.pages.get('sprites')?.busy()) return;
        const changed = signature !== this.signature;
        this.signature = signature;
        this.catalog.replace(result.entries);
        if (!changed) return;
        for (const [id,page] of this.pages) {
            page.refresh();
        }
    }

    show(id) {
        if (this.active === id) return;
        const previous = this.pages.get(this.active);
        if (this.pages.get('sprites')?.busy()) {
            this.notify(Error('Finalisez ou annulez la remarque.')); return;
        }
        previous?.suspend?.();
        if (id === 'wiki' && !/^#wiki(?:\/|$)/.test(location.hash)) history.pushState(null,'','#wiki');
        if (id !== 'wiki' && location.hash !== '#'+id && !(id==='levels'&&location.hash.startsWith('#levels/')))
            history.pushState(null,'','#'+id);
        let page = this.pages.get(id);
        if (!page) {
            const Workspace = {sprites:SpriteWorkspace, audio:AudioWorkspace, levels:LevelEditor, stadium:StadiumWorkspace, vestiaire:VestiaireWorkspace, wiki:WikiWorkspace}[id];
            page = new Workspace(this);
            this.pages.set(id,page);
        }
        this.active = id;
        for (const node of [...this.root.children]) { if (node === this.pages.get('levels')?.host) node.hidden = node !== page.host; else if (node !== page.host) node.remove(); }
        page.host.hidden=false; if (!page.host.isConnected) this.root.append(page.host);

        page.resume?.();
    }

    dispose() {
        clearInterval(this.timer);
        window.removeEventListener('hashchange',this.onRoute);
        for (const page of this.pages.values()) page.dispose();
        this.api.release();
    }
}

const board = new ProductionBoard();
board.start().catch(error => { document.documentElement.dataset.error = 'true'; board.notify(error); });
