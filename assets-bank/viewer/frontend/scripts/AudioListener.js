import {ChoiceRail} from './ChoiceRail.js';
/* One media owner, static waveform peaks, one row per finish. No synthesis in this viewer. */
export class AudioListener {
    constructor(data,root,playback) {
        this.root=root;this.playback=playback;
        this.data=data;
        this.audio=root.querySelector('audio');
        this.audio.volume=.65;
        this.rows=new Map();
        this.positions=new Map();
        this.active=null;
        this.request=0;
        this.wantsPlay=false;
        this.pendingSeek=null;
        this.build();
        this.bind();
        this.resize=new ResizeObserver(()=>this.drawAll());
        this.resize.observe(this.root.querySelector('.models'));
        this.drawAll();
        this.root.querySelector('.summary').textContent=`${data.groups.length} modèles · ${data.tracks.length} variantes`;
        this.status('');

    }
    build() {
        const container=this.root.querySelector('.models');
        for(const group of this.data.groups){
            const section=document.createElement('section');
            section.className='model';section.dataset.model=group.id;section.style.setProperty('--model-color',group.color);
            const title=document.createElement('h2');title.textContent=group.name;
            const count=document.createElement('small');count.textContent=group.tracks.length+' variante'+(group.tracks.length>1?'s':'');title.append(count);section.append(title);
            for(const id of group.tracks){
                const track=this.data.tracks.find(item=>item.id===id),row=document.createElement('article');
                row.className='track';row.dataset.finish=id;
                const head=document.createElement('div');head.className='track-head';
                const play=document.createElement('button');play.className='play';play.textContent='▶';play.setAttribute('aria-label','Écouter '+track.label);
                const name=document.createElement('span');name.className='track-name';name.textContent=track.name;
                const phase=document.createElement('span');phase.className='track-phase';phase.textContent=track.chapters[0].label;
                const time=document.createElement('span');time.className='track-position';time.textContent='0:00 / '+this.format(track.duration);
                head.append(play,name,phase,time);
                if(track.temporary){const badge=document.createElement('span');badge.className='temporary';badge.textContent='Proposition';head.append(badge);}
                const wave=document.createElement('div');wave.className='wave';wave.tabIndex=0;wave.setAttribute('role','slider');
                wave.setAttribute('aria-label','Position dans '+track.label);wave.setAttribute('aria-valuemin','0');wave.setAttribute('aria-valuemax',String(track.duration));wave.setAttribute('aria-valuenow','0');
                const canvas=document.createElement('canvas'),cursor=document.createElement('span');cursor.className='playhead';wave.append(canvas,cursor);
                const rail=document.createElement('div');rail.className='chapters';rail.setAttribute('aria-label','Phases de '+track.label);
                const buttons=track.chapters.map((chapter,index)=>{
                    const button=document.createElement('button');button.className='chapter';button.dataset.chapter=chapter.id;
                    const number=document.createElement('span');number.textContent=String(index+1).padStart(2,'0');button.append(number,document.createTextNode(chapter.label));
                    button.title=chapter.label+' · '+this.format(chapter.start);button.onclick=()=>this.play(track,chapter.start);rail.append(button);return button;
                });
                ChoiceRail.bind(rail);
                row.append(head,wave,rail);section.append(row);
                this.rows.set(id,{track,row,play,phase,time,wave,canvas,cursor,buttons,color:group.color,chapter:-1});
                play.onclick=()=>{if(this.active===track&&this.wantsPlay)this.pause();else this.play(track);};
                wave.onclick=event=>{
                    if(event.button!==0)return;
                    const bounds=wave.getBoundingClientRect(),position=Math.max(0,Math.min(track.duration,(event.clientX-bounds.left)/bounds.width*track.duration));
                    this.play(track,position);
                };
                wave.onkeydown=event=>{
                    const old=this.position(track);let position;
                    if(event.key==='ArrowLeft')position=Math.max(0,old-2);
                    if(event.key==='ArrowRight')position=Math.min(track.duration,old+2);
                    if(event.key==='Home')position=0;
                    if(event.key==='End')position=track.duration-.05;
                    if(position!==undefined){event.preventDefault();this.play(track,position);}
                };
            }
            container.append(section);
        }
    }
    bind() {
        const matches=()=>this.active&&this.audio.currentSrc===new URL(this.active.src,location.href).href;
        this.audio.addEventListener('loadedmetadata',()=>{
            if(!matches())return;
            if(this.pendingSeek!==null){this.audio.currentTime=Math.min(this.pendingSeek,this.active.duration-.01);this.pendingSeek=null;}
            this.update(this.active);
        });
        this.audio.addEventListener('playing',()=>{if(matches()){this.rows.get(this.active.id).row.classList.remove('loading');this.status('');}});
        this.audio.addEventListener('waiting',()=>{if(this.active&&this.wantsPlay){this.rows.get(this.active.id).row.classList.add('loading');this.status('Chargement : '+this.active.label+'…');}});
        this.audio.addEventListener('ended',()=>{if(this.active){this.wantsPlay=false;this.positions.set(this.active.id,this.active.duration);this.update(this.active);this.status('');}});
        this.audio.addEventListener('error',()=>{
            if(!matches())return;
            const row=this.rows.get(this.active.id);row.row.classList.add('failed');row.row.classList.remove('loading');
            this.wantsPlay=false;this.update(this.active);row.phase.textContent='Son indisponible · réessayer';this.status('Chargement impossible : '+this.active.label,true);
        });
    }
    destroy() {
        this.pause();this.resize.disconnect();cancelAnimationFrame(this.frame);
        this.audio.removeAttribute('src');this.audio.load();
        if(this.playback.active===this)this.playback.active=null;
    }
    position(track) {
        if(this.active===track)return this.pendingSeek??Math.min(track.duration,this.audio.currentTime||0);
        return this.positions.get(track.id)||0;
    }
    play(track,position) {
        this.playback.activate(this);
        const previous=this.active,request=++this.request;
        if(previous)this.positions.set(previous.id,this.position(previous));
        this.audio.pause();
        const next=position??this.positions.get(track.id)??0;
        this.active=track;this.wantsPlay=true;this.pendingSeek=next>=track.duration-.02?0:next;
        const row=this.rows.get(track.id);row.row.classList.remove('failed');row.row.classList.add('loading');
        if(previous!==track||this.audio.src!==new URL(track.src,location.href).href||this.audio.error){this.audio.src=track.src;this.audio.load();}
        else if(this.audio.readyState>=1){this.audio.currentTime=this.pendingSeek;this.pendingSeek=null;}
        if(previous)this.update(previous);
        this.update(track);this.status('Chargement : '+track.label+'…');
        this.animate();
        this.audio.play().catch(error=>{
            if(request!==this.request)return;
            this.wantsPlay=false;row.row.classList.remove('loading');this.update(track);
            if(error.name!=='AbortError')this.status('Lecture interrompue. Appuyez sur ▶ pour réessayer.',true);
        });
    }
    pause() {
        ++this.request;this.wantsPlay=false;this.audio.pause();cancelAnimationFrame(this.frame);this.frame=null;
        if(this.active){this.positions.set(this.active.id,this.position(this.active));this.rows.get(this.active.id).row.classList.remove('loading');this.update(this.active);}
        this.status('');
    }
    animate() {
        if(this.frame)return;
        const tick=()=>{this.frame=null;if(!this.wantsPlay||this.suspended)return;if(this.active)this.update(this.active);this.frame=requestAnimationFrame(tick);};
        this.frame=requestAnimationFrame(tick);
    }
    update(track) {
        const row=this.rows.get(track.id),position=this.position(track),playing=this.active===track&&this.wantsPlay;
        row.row.classList.toggle('playing',playing);row.play.textContent=playing?'Ⅱ':'▶';row.play.setAttribute('aria-label',(playing?'Pause : ':'Écouter ')+track.label);
        row.cursor.style.left=Math.min(100,position/track.duration*100)+'%';
        row.time.textContent=this.format(position)+' / '+this.format(track.duration);
        row.wave.setAttribute('aria-valuenow',position.toFixed(2));
        const found=track.chapters.findIndex(chapter=>position<chapter.end),index=found<0?track.chapters.length-1:found;
        if(index!==row.chapter){row.chapter=index;row.buttons.forEach((button,i)=>button.classList.toggle('current',i===index));}
        const chapter=track.chapters[index],marker=chapter.markers.filter(marker=>marker.at<=position).at(-1);
        const label=row.row.classList.contains('failed')?'Son indisponible · réessayer':chapter.label+(marker&&marker.label!==chapter.label?' · '+marker.label:'');
        if(row.phase.textContent!==label)row.phase.textContent=label;
    }
    drawAll() {
        if(this.suspended)return;
        for(const row of this.rows.values()){
            const width=row.wave.clientWidth,height=row.wave.clientHeight,dpr=Math.min(devicePixelRatio||1,2);
            if(!width||!height)continue;
            row.canvas.width=Math.round(width*dpr);row.canvas.height=Math.round(height*dpr);
            const ctx=row.canvas.getContext('2d');ctx.scale(dpr,dpr);ctx.clearRect(0,0,width,height);
            ctx.strokeStyle='#2b394a';ctx.lineWidth=1;ctx.beginPath();ctx.moveTo(0,height/2);ctx.lineTo(width,height/2);ctx.stroke();
            for(const chapter of row.track.chapters){const x=chapter.start/row.track.duration*width;ctx.fillStyle='#ffffff05';if(row.track.chapters.indexOf(chapter)%2)ctx.fillRect(x,0,(chapter.end-chapter.start)/row.track.duration*width,height);ctx.fillStyle='#68809a55';ctx.fillRect(x,0,1,height);}
            ctx.strokeStyle=row.color;ctx.globalAlpha=.8;ctx.beginPath();
            if(!row.track.peaks?.length)continue;
            for(let pixel=0;pixel<width;pixel++){
                const first=Math.floor(pixel/width*row.track.peaks.length),last=Math.max(first+1,Math.floor((pixel+1)/width*row.track.peaks.length));
                let low=0,high=0;for(let i=first;i<last;i++){low=Math.min(low,row.track.peaks[i][0]);high=Math.max(high,row.track.peaks[i][1]);}
                ctx.moveTo(pixel+.5,height/2-high/32768*(height*.46));ctx.lineTo(pixel+.5,height/2-low/32768*(height*.46));
            }
            ctx.stroke();ctx.globalAlpha=1;
        }
    }
    format(seconds) {const value=Math.floor(Math.max(0,seconds));return Math.floor(value/60)+':'+String(value%60).padStart(2,'0');}
    status(text,error=false) {const status=this.root.querySelector('.status');status.textContent=text;status.hidden=!text;status.classList.toggle('error',error);}
}
