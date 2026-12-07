import {element,option} from './api.js';
import {reviewButton,reviewIcon} from './ReviewIcons.js';
import {AnimationTimeline} from './AnimationTimeline.js';
import {SpriteComposition} from './SpriteComposition.js';

const number = value => new Intl.NumberFormat('fr-FR',{maximumFractionDigits:3}).format(value);

// Each review pane owns playback, frame loading and its chosen equipment revision.
export class SpritePlayback {
    constructor(cell) {
        this.cell = cell;
        this.speed = 1;
        this.cache = new Map();
        this.root = element('div','sprite-playback');
        this.root.hidden = true;
        this.root.innerHTML = '<div class="animation-choices"><select aria-label="Animation"></select><select aria-label="Équipement"></select></div>' +
            '<div class="animation-transport">'+reviewButton('left','Frame précédente','previous-frame')+reviewButton('play','Lire l’animation','play-animation')+
            reviewButton('right','Frame suivante','next-frame')+'<input type="range" min="0" value="0" aria-label="Frame de l’animation">'+
            '<output class="animation-position"></output><select aria-label="Vitesse de lecture"><option value="0.25">×0,25</option><option value="0.5">×0,5</option><option value="1" selected>×1</option><option value="2">×2</option></select></div>'+
            '<div class="animation-summary"></div>';
        cell.root.querySelector('.stage').append(this.root);
        this.clipSelect=this.root.querySelector('[aria-label="Animation"]');
        this.equipmentSelect=this.root.querySelector('[aria-label="Équipement"]');
        this.slider=this.root.querySelector('input');
        this.playButton=this.root.querySelector('.play-animation');
        this.clipSelect.onchange=()=>this.changeClip(this.clipSelect.value);
        this.equipmentSelect.onchange=()=>{ this.equipmentKey=this.equipmentSelect.value; this.load().catch(error=>this.error(error)); };
        this.root.querySelector('[aria-label="Vitesse de lecture"]').onchange=event=>{this.speed=Number(event.target.value);this.cell.inspector.updateAnimation();};
        this.playButton.onclick=()=>this.playing ? this.pause() : this.play();
        this.root.querySelector('.previous-frame').onclick=()=>this.step(-1);
        this.root.querySelector('.next-frame').onclick=()=>this.step(1);
        this.slider.oninput=()=>{if(this.locked())return;this.pause();this.timeline.seek(Number(this.slider.value));this.render();};
        this.onVisibility=()=>{this.lastTime=null;};
        document.addEventListener('visibilitychange',this.onVisibility);
    }

    locked() { return this.cell.page.busy() || this.loading || !this.timeline; }

    async select(configuration, frameId) {
        this.pause(); this.cache.clear(); this.configuration=configuration;
        this.frames=new Map(configuration.frames.map(frame=>[frame.id,frame]));
        const clips=configuration.animations || [];
        const clip=clips.find(item=>item.steps.some(step=>step.frame===frameId)) || clips[0];
        this.clips=clips;
        this.clipSelect.replaceChildren();
        for(const item of clips) option(this.clipSelect,item.id,item.name);
        this.root.hidden=!clips.length;
        this.cell.root.classList.toggle('has-animation',!!clips.length);
        this.clip=clip || {id:'',name:'',mode:'hold',steps:[{frame:frameId}]};
        this.timeline=new AnimationTimeline(this.clip);
        if(clip) this.timeline.seek(Math.max(0,clip.steps.findIndex(step=>step.frame===frameId)));
        this.clipSelect.value=this.clip.id;
        await this.load();
    }

    async changeClip(id) {
        if(this.locked())return;
        const resume=this.playing;
        this.pause(); this.clip=this.clips.find(clip=>clip.id===id);
        this.timeline=new AnimationTimeline(this.clip);
        try { await this.load(); if(resume)this.play(); } catch(error){this.error(error);}
    }

    choices() {
        const types=new Set(this.clip.steps.map(step=>this.frames.get(step.frame).socket?.type).filter(Boolean));
        this.equipmentChoices=new Map();
        for(const entry of this.cell.app.catalog.sprites) for(const configuration of entry.configurations) {
            if(types.has(configuration.attachment?.type)) this.equipmentChoices.set(entry.key+'|'+configuration.id,{entry,configuration});
        }
        if(!this.equipmentChoices.has(this.equipmentKey)) this.equipmentKey='';
        this.equipmentSelect.replaceChildren(); option(this.equipmentSelect,'','Sans équipement');
        for(const [key,{entry,configuration}] of this.equipmentChoices) option(this.equipmentSelect,key,
            entry.name+' · '+this.cell.app.catalog.versionLabel(entry)+(configuration.id==='base/default'?'':' · '+configuration.id));
        this.equipmentSelect.value=this.equipmentKey;
        this.equipmentSelect.hidden=!types.size;
    }

    refreshEquipment() {
        if(!this.timeline || this.loading || this.cell.page.busy())return;
        const previous=this.equipment;
        this.choices();
        const current=this.equipmentChoices.get(this.equipmentKey);
        if(previous && (!current || current.entry.revision!==previous.entry.revision)){
            this.load().catch(error=>this.error(error));
        }
    }

    async image(frame, key=frame.url) {
        if(!this.cache.has(key)) this.cache.set(key,(async()=>{
            return this.cell.app.api.image(frame.url);
        })().catch(error=>{this.cache.delete(key);throw error;}));
        return this.cache.get(key);
    }

    async load() {
        this.pause();
        const ticket=this.ticket=(this.ticket || 0)+1;
        this.loading=true; this.cell.loading=true; this.cell.updateDownload();
        this.cell.frame=null;this.cell.viewer.image=null;this.cell.viewer.draw();this.composition=null;
        this.cell.status.textContent='Chargement de l’animation…';
        this.choices(); this.locks();
        const frames=[...new Set(this.clip.steps.map(step=>step.frame))].map(id=>this.frames.get(id));
        const images=new Map(); let next=0;
        try {
            await Promise.all(Array.from({length:Math.min(6,frames.length)},async()=>{
                while(next<frames.length && ticket===this.ticket){const frame=frames[next++];images.set(frame.id,await this.image(frame));}
            }));
            let equipment=null;
            const choice=this.equipmentChoices.get(this.equipmentKey);
            if(choice){
                const frame=choice.configuration.frames.find(item=>item.id===choice.configuration.attachment.frame);
                equipment={...choice,frame,image:await this.image(frame),pivot:frame.pivot};
            }
            if(this.disposed || ticket!==this.ticket)return;
            this.equipment=equipment;
            this.composition=new SpriteComposition(this.configuration,frames,images,equipment);
            this.loading=false; this.cell.loading=false;
            this.cell.root.querySelector('.cell-error').hidden=true;
            this.render();
        } finally {
            if(ticket===this.ticket){this.loading=false;this.cell.loading=false;this.cell.updateDownload();this.locks();}
        }
    }

    error(error) {
        this.pause();
        const node=this.cell.root.querySelector('.cell-error'); node.replaceChildren(document.createTextNode(error.message+' '));
        const retry=element('button','','Réessayer'); retry.onclick=()=>this.load().catch(value=>this.error(value)); node.append(retry);node.hidden=false;
        this.cell.status.textContent='Animation indisponible';
    }

    render() {
        if(!this.composition || this.loading || this.cell.viewer.frozen || this.cell.inspector.detail)return;
        const index=this.timeline.index, frame=this.frames.get(this.clip.steps[index].frame);
        const previous=this.frames.get(this.clip.steps[index ? index-1 : this.clip.mode==='loop'?this.clip.steps.length-1:0].frame);
        const canvas=this.composition.render(frame,this.onion?previous:null);
        this.cell.frame=frame;this.cell.frameId=frame.id;
        this.cell.viewer.present(canvas,{pivot:this.composition.pivot,ghost:this.onion?this.composition.ghost:null,
            showPivot:this.showPivot,review:this.review()});
        this.slider.max=String(this.clip.steps.length-1);this.slider.value=String(index);
        this.root.querySelector('.animation-position').textContent=(index+1)+' / '+this.clip.steps.length;
        const cadence=this.clip.mode==='hold'?'Pose maintenue':this.timeline.cadence ? number(this.timeline.cadence)+' images/s':'Cadence variable';
        this.root.querySelector('.animation-summary').textContent=this.clip.steps.length+' frames · '+cadence+
            (this.timeline.duration?' · '+number(this.timeline.duration)+' s':'');
        this.cell.status.textContent=frame.width+' × '+frame.height+' px · '+this.configuration.pixelsPerUnit+' px/m · '+this.cell.entry.revision.slice(0,12);
        this.cell.inspector.updateAnimation();
        this.cell.updateDownload();
    }

    review() {
        return {frame:this.clip.steps[this.timeline.index].frame,
            ...(this.clip.id?{animation:this.clip.id,animationIndex:this.timeline.index,animationTime:this.timeline.time}:{}),
            equipment:this.equipment ? {asset:this.equipment.entry.id,revision:this.equipment.entry.revision,
                configuration:this.equipment.configuration.id,frame:this.equipment.configuration.attachment.frame,
                space_id:this.equipment.entry.space_id}:null,
            showPivot:!!this.showPivot,onion:!!this.onion};
    }

    info() {
        if(!this.clip?.id)return [];
        return [['Animation',this.clip.name],['Frames',String(this.clip.steps.length)],['Frame actuelle',(this.timeline.index+1)+' / '+this.clip.steps.length],
            ['Cadence',this.clip.mode==='hold'?'Pose maintenue':this.timeline.cadence?number(this.timeline.cadence)+' images/s':'Variable'],
            ['Durée totale',this.timeline.duration?number(this.timeline.duration)+' s':'Illimitée'],
            ['Durée de la frame',this.clip.mode==='hold'?'Illimitée':number(this.clip.steps[this.timeline.index].duration*1000)+' ms'],
            ['Lecture',{loop:'Boucle',once:'Unique, puis maintien',hold:'Pose maintenue'}[this.clip.mode]],['Prévisualisation','×'+number(this.speed)]];
    }

    play() {
        if(this.locked() || this.clip.mode==='hold')return;
        if(this.timeline.time>=this.timeline.duration)this.timeline.seek(0);
        this.playing=true;this.lastTime=null;this.locks();
        const tick=now=>{
            if(!this.playing || this.disposed)return;
            if(this.cell.viewer.frozen || this.cell.inspector.detail){this.pause();return;}
            if(!document.hidden && this.cell.visible!==false && !this.cell.page.suspended){
                const elapsed=this.lastTime===null?0:(now-this.lastTime)/1000;
                this.lastTime=now;
                const index=this.timeline.index,active=this.timeline.advance(elapsed*this.speed);
                if(index!==this.timeline.index)this.render();
                if(!active){this.pause();return;}
            }else this.lastTime=null;
            this.raf=requestAnimationFrame(tick);
        };
        this.raf=requestAnimationFrame(tick);
    }

    pause() {
        this.playing=false;this.lastTime=null;cancelAnimationFrame(this.raf);this.locks();
    }

    step(delta) {
        if(this.locked())return;
        this.pause();
        let index=this.timeline.index+delta;
        if(this.clip.mode==='loop') index=(index+this.clip.steps.length)%this.clip.steps.length;
        this.timeline.seek(index);this.render();
    }

    locks() {
        if(!this.root)return;
        for(const control of this.root.querySelectorAll('button,input,select')) control.disabled=this.locked();
        this.playButton.disabled=this.locked() || this.clip?.mode==='hold';
        this.playButton.innerHTML=reviewIcon(this.playing?'pause':'play');
        const label=this.playing?'Mettre en pause':'Lire l’animation';this.playButton.setAttribute('aria-label',label);this.playButton.title=label;
    }

    clear() {this.pause();this.ticket=(this.ticket||0)+1;this.cache.clear();this.composition=null;this.timeline=null;this.root.hidden=true;this.cell.root.classList.remove('has-animation');}
    dispose() {this.clear();this.disposed=true;document.removeEventListener('visibilitychange',this.onVisibility);}
}
