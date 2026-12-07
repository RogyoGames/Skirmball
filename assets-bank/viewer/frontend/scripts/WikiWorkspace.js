import {element} from './api.js';
import {ViewerNavigation} from './ViewerNavigation.js';

export class WikiWorkspace {
  constructor(app){
    this.app=app;this.host=element('section','wiki-workspace');
    this.host.innerHTML='<header class="application-bar">'+ViewerNavigation.markup('wiki')+'</header><div class="wiki-body"><aside class="wiki-index"><input type="search" aria-label="Rechercher dans le wiki" placeholder="Rechercher dans le wiki"><nav class="wiki-list"></nav></aside><article class="wiki-article"></article></div>';
    ViewerNavigation.bind(app,this.host);this.search=this.host.querySelector('input');this.search.oninput=()=>this.route();this.articles=[];
  }
  async resume(){try{this.articles=(await this.app.api.json('/api/wiki')).articles;this.route();}catch(e){this.app.notify(e);}}
  route(){
    const filter=this.search.value.toLocaleLowerCase();const found=this.articles.filter(a=>(a.title+' '+a.text).toLocaleLowerCase().includes(filter));
    const selected=found.find(a=>location.hash==='#wiki/'+a.id)||found[0];const buttons=found.map(a=>{
      const b=element('button','',a.title);b.setAttribute('aria-pressed',String(selected===a));b.onclick=()=>{location.hash='wiki/'+a.id;};return b;});
    this.host.querySelector('nav.wiki-list').replaceChildren(...buttons);const body=this.host.querySelector('article');body.replaceChildren();
    if(!selected){body.append(element('p','','Aucune fiche correspondante.'));return;}
    body.append(element('h2','',selected.title));for(const p of selected.text.split(/\n\s*\n/))body.append(element('p','',p));
  }
  refresh(){}dispose(){}
}
