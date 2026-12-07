import {element} from './api.js';

// One pane's download menu retains the frame export and offers its portable atlas.
export class SpriteDownloads {
    constructor(cell) {
        this.cell=cell;
        this.button=cell.root.querySelector('.download-sprite');
        this.button.title='Télécharger';this.button.setAttribute('aria-label','Télécharger');
        this.button.setAttribute('aria-haspopup','menu');this.button.setAttribute('aria-expanded','false');
        this.menu=element('div','sprite-download-menu');this.menu.hidden=true;this.menu.setAttribute('role','menu');
        this.menu.innerHTML='<button class="download-current" role="menuitem">Image affichée (.png)</button><button class="download-atlas" role="menuitem">Atlas + JSON (.zip)</button>';
        document.body.append(this.menu);
        this.button.onclick=()=>this.menu.hidden?this.open():this.close();
        this.menu.querySelector('.download-current').onclick=()=>{this.close();cell.download().catch(cell.app.notify);};
        this.menu.querySelector('.download-atlas').onclick=()=>{this.close();this.archive().catch(cell.app.notify);};
        this.outside=event=>{if(!this.menu.contains(event.target)&&!this.button.contains(event.target))this.close(false);};
        this.keys=event=>{
            if(this.menu.hidden)return;
            if(event.key==='Escape'){event.preventDefault();this.close();}
            if(event.key==='ArrowDown'||event.key==='ArrowUp'){
                event.preventDefault();const options=[...this.menu.querySelectorAll('button:not(:disabled)')],index=options.indexOf(document.activeElement);
                options[(index+(event.key==='ArrowDown'?1:-1)+options.length)%options.length]?.focus();
            }
        };
        this.resize=()=>{if(!this.menu.hidden)this.position();};
        document.addEventListener('pointerdown',this.outside);
        document.addEventListener('keydown',this.keys);
        window.addEventListener('resize',this.resize);
    }

    update() {
        const unavailable=!this.cell.frame||this.cell.loading||this.cell.page.busy();
        this.button.disabled=unavailable;
        this.menu.querySelector('.download-atlas').disabled=unavailable||!this.cell.entry?.packageUrl;
        if(unavailable)this.close(false);
    }

    position() {
        const anchor=this.button.getBoundingClientRect(),box=this.menu.getBoundingClientRect();
        this.menu.style.left=Math.max(8,Math.min(anchor.right-box.width,innerWidth-box.width-8))+'px';
        this.menu.style.top=Math.min(anchor.bottom+4,innerHeight-box.height-8)+'px';
    }

    open() {this.update();if(this.button.disabled)return;this.menu.hidden=false;this.button.setAttribute('aria-expanded','true');this.position();this.menu.querySelector('button').focus();}
    close(focus=true) {const wasOpen=!this.menu.hidden;this.menu.hidden=true;this.button.setAttribute('aria-expanded','false');if(wasOpen&&focus)this.button.focus();}

    async archive() {
        if(this.cell.loading||this.cell.page.busy()||!this.cell.entry?.packageUrl)return;
        const entry=this.cell.entry,response=await this.cell.app.api.request(entry.packageUrl);
        const url=URL.createObjectURL(await response.blob()),link=element('a');
        link.href=url;link.download=entry.id.split('/').at(-1)+'-atlas.zip';link.click();
        setTimeout(()=>URL.revokeObjectURL(url),60000);
    }

    dispose() {
        document.removeEventListener('pointerdown',this.outside);document.removeEventListener('keydown',this.keys);
        window.removeEventListener('resize',this.resize);this.menu.remove();
    }
}
