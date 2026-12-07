import {ViewerNavigation} from './ViewerNavigation.js';
import {startLevel} from '../level/trace-demo.js';

export class LevelEditor {
    constructor(app) {
        this.app=app;this.host=document.createElement('section');this.host.className='level-workspace';
        this.host.innerHTML='<header class="application-bar">'+ViewerNavigation.markup('levels')+'</header><div class="level-surface"></div>';
        this.surface=this.host.querySelector('.level-surface');this.root=this.surface.attachShadow({mode:'open'});
        this.root.levelServices={api:app.api,catalog:app.catalog};
        ViewerNavigation.bind(app,this.host);
    }
    get dirty(){return !!window.levelEditorDirty;}
    refresh(){}
    resume(){this.loading??=this.mount().catch(error=>{this.app.notify(error);this.loading=null;});this.route();}
    async route(){const hash=location.hash,m=/^#levels\/([a-z0-9-]+)\/zones\/([a-z0-9-]+)(?:\/([a-z0-9-]+))?$/.exec(hash);
        if(m&&this.loading){const editor=await this.loading;if(location.hash===hash)await editor?.openRoute(...m.slice(1));}}

    async mount(){
        const page=new URL('../level/trace.html',import.meta.url),response=await fetch(page);
        if(!response.ok)throw Error('Le Level Editor est indisponible.');
        const layout=new DOMParser().parseFromString(await response.text(),'text/html');layout.querySelectorAll('script').forEach(n=>n.remove());
        const styles=[...layout.querySelectorAll('link[rel=stylesheet]')].map(link=>{
            const css=document.createElement('link');css.rel='stylesheet';css.href=new URL(link.getAttribute('href'),page);return css;});
        const ready=Promise.all(styles.map(css=>new Promise((resolve,reject)=>{css.onload=resolve;css.onerror=()=>reject(Error('Le style de l’éditeur est indisponible.'));})));
        this.root.replaceChildren(...styles,...[...layout.body.children].map(node=>document.importNode(node,true)));
        await ready;return startLevel(this.root);
    }
    suspend(){window.pauseLevelTrial?.();}
    dispose(){this.suspend();}
}
