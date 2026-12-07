import {element} from './api.js';
import {reviewButton} from './ReviewIcons.js';
import {PagedList} from './PagedList.js';

// The retained side inspector owns image information and exact-version frozen review UI.
export class SpriteInspector {
    constructor(cell) {
        this.cell = cell;
        this.host = cell.root.querySelector('.model-inspector');
        this.notes = [];
        this.tab = 'image';
        this.host.innerHTML = '<div class="inspector-tabs" role="tablist"><button role="tab" data-tab="image">Image</button>' +
            '<button role="tab" data-tab="notes">Remarques</button></div><div class="inspector-content"></div>';
        this.content = this.host.querySelector('.inspector-content');
        for (const button of this.host.querySelectorAll('[data-tab]')) button.onclick = () => {
            if (this.editing || this.detail) return;
            if (button.dataset.tab === 'image') this.showImage(); else this.showNotes();
        };
        this.setOpen(innerWidth > 600);
        this.bindDivider();
        this.showImage();
    }

    bindDivider() {
        const divider = this.cell.root.querySelector('.inspector-divider');
        const resize = width => this.cell.root.style.setProperty('--inspector-width',Math.min(340,Math.max(200,width))+'px');
        divider.onpointerdown = event => { divider.setPointerCapture(event.pointerId); event.preventDefault(); };
        divider.onpointermove = event => {
            if (divider.hasPointerCapture(event.pointerId)) resize(this.cell.root.getBoundingClientRect().right-event.clientX);
        };
        divider.onpointerup = event => { if (divider.hasPointerCapture(event.pointerId)) divider.releasePointerCapture(event.pointerId); };
        divider.onkeydown = event => {
            if (!['Home','ArrowLeft','ArrowRight'].includes(event.key)) return;
            event.preventDefault();
            resize(event.key === 'Home' ? 222 : this.host.clientWidth+(event.key === 'ArrowLeft' ? 8 : -8));
        };
    }

    setOpen(open) {
        this.open = open;
        this.cell.root.classList.toggle('inspector-closed',!open);
        this.cell.root.querySelector('.toggle-inspector').setAttribute('aria-pressed',String(open));
        if (this.cell.page.workspace) this.cell.page.workspace.layout();
    }

    clear(tab) {
        this.list?.dispose(); this.list = null;
        this.content.replaceChildren();
        this.tab = tab;
        for (const button of this.host.querySelectorAll('[role=tab]'))
            button.setAttribute('aria-selected',String(button.dataset.tab === tab));
    }

    showImage() {
        if (this.editing || this.detail) return;
        this.clear('image');
        this.content.append(element('div','inspector-heading','Image du sprite'));
        const body = element('div','sprite-information'),frame = this.cell.frame,config = this.cell.configuration;
        if (!frame) body.append(element('p','inspector-empty','Aucun asset sélectionné.'));
        else {
            for (const [label,value] of [['Image',frame.id],['Dimensions',frame.width+' × '+frame.height+' px'],
                ['Échelle',config.pixelsPerUnit+' px/m'],['Pivot',frame.pivot.join(' · ')],
                ['Révision',this.cell.entry.revision.slice(0,12)]]) {
                const row = element('p'); row.dataset.information=label; row.append(element('span','',label),element('strong','',value)); body.append(row);
            }
        }
        this.content.append(body);
        if(this.cell.playback?.clip?.id){
            this.animationBody=element('div','sprite-information animation-information');this.content.append(this.animationBody);
            const controls=element('div','animation-inspection');
            for(const [key,text] of [['showPivot','Afficher le pivot'],['onion','Frame précédente en transparence']]){
                const label=element('label'),input=element('input');input.type='checkbox';input.checked=!!this.cell.playback[key];
                input.onchange=()=>{if(this.cell.page.busy()){input.checked=!!this.cell.playback[key];return;}this.cell.playback[key]=input.checked;this.cell.playback.render();};
                label.append(input,document.createTextNode(text));controls.append(label);
            }
            this.content.append(controls);this.updateAnimation();
        }
    }

    updateAnimation() {
        if(this.tab!=='image' || this.editing || this.detail || !this.cell.playback?.clip?.id)return;
        if(!this.animationBody?.isConnected){this.showImage();return;}
        const imageRow=this.content.querySelector('[data-information="Image"] strong');if(imageRow)imageRow.textContent=this.cell.frameId;
        const values=this.cell.playback.info();
        if(this.animationBody.dataset.clip!==this.cell.playback.clip.id){
            this.animationBody.replaceChildren();this.animationBody.dataset.clip=this.cell.playback.clip.id;
            for(const [label,value] of values){const row=element('p');row.append(element('span','',label),element('strong','',value));this.animationBody.append(row);}
            const details=element('details'),summary=element('summary','','Durées par frame');details.append(summary);
            this.cell.playback.clip.steps.forEach((step,index)=>details.append(element('div','',String(index+1)+' · '+step.frame+' · '+(step.duration?(step.duration*1000).toLocaleString('fr-FR',{maximumFractionDigits:3})+' ms':'Maintenue'))));
            this.animationBody.append(details);
        }else this.animationBody.querySelectorAll('p>strong').forEach((node,index)=>{node.textContent=values[index][1];});
    }

    async loadNotes() {
        const entry = this.cell.entry;
        if (!entry) return;
        const {notes} = await this.cell.app.api.json('/api/remarks?asset='+encodeURIComponent(entry.id)+'&namespace='+this.cell.app.namespace);
        if (this.cell.disposed || this.cell.entry !== entry) return;
        this.notes = notes;
        if (this.tab === 'notes' && !this.editing && !this.detail) this.showNotes();
    }

    showNotes() {
        this.clear('notes');
        const heading = element('div','inspector-heading','Remarques');
        const filter = element('label','remark-filter');
        const checkbox = element('input'); checkbox.type = 'checkbox'; checkbox.checked = !!this.appearanceOnly;
        filter.append(checkbox,document.createTextNode('Apparence active'));
        checkbox.onchange = () => { this.appearanceOnly = checkbox.checked; this.showNotes(); };
        const list = element('div','inspector-list');
        this.content.append(heading,filter,list);
        this.list = new PagedList(list,() => 82,'Aucune remarque.');
        const notes = this.notes.filter(note => !this.appearanceOnly || (note.configuration === this.cell.configuration?.id && note.revision === this.cell.entry?.revision));
        this.list.set(notes,note => {
            const button = element('button','remark-item'); button.dataset.focusKey = note.id;
            const image = element('img'); image.alt = 'Vue annotée';
            this.cell.app.api.mediaUrl(note.capture_url).then(url => { if (image.isConnected) image.src = url; }).catch(this.cell.app.notify);
            const body = element('span');
            body.append(element('p','',note.text || 'Remarque sans texte'),element('small','',
                note.configuration+' · v'+note.version+(note.views?.length > 1 ? ' · '+note.views.length+' vues' : '')));
            button.append(image,body);
            button.onclick = () => this.openNote(note).catch(error => this.error(error));
            return button;
        });
    }

    showDraft(count) {
        if (this.editing) {
            this.content.querySelector('.draft-view-count').textContent = count+' vue(s)';
            return;
        }
        this.clear('notes'); this.editing = true; this.setOpen(true);
        this.content.append(element('div','inspector-heading','Nouvelle remarque'),element('p','draft-view-count',count+' vue(s)'));
        const text = element('div','remark-text'); this.field = element('textarea'); this.field.maxLength = 6000;
        this.field.placeholder = 'Remarque facultative'; this.field.ariaLabel = 'Remarque';
        text.append(this.field);
        this.errorNode = element('p','save-error'); this.errorNode.hidden = true;
        const actions = element('div','inspector-actions');
        this.saveButton = element('button','save-note','OK');
        this.saveButton.onclick = () => this.cell.page.saveRemark(this.field.value);
        const cancel = element('button','cancel-note','Annuler la remarque'); cancel.onclick = () => this.cell.page.cancelDraft();
        actions.append(this.saveButton,cancel); this.content.append(text,this.errorNode,actions);
    }

    endDraft() { if (this.editing) { this.editing = false; this.showNotes(); } }
    focusDraft() { this.field?.focus({preventScroll:true}); }
    setSaving(saving) {
        this.field && (this.field.disabled = saving);
        for (const button of this.content.querySelectorAll('.inspector-actions button')) button.disabled = saving;
    }

    async openNote(note) {
        if (this.cell.page.busy()) return;
        this.cell.playback.pause();
        this.detail = note; this.viewIndex = 0;
        this.clear('notes'); this.setOpen(true);
        const back = element('div','inspector-heading'); back.innerHTML = reviewButton('back','Fermer la remarque','close-note');
        back.append(document.createTextNode('Vue figée · v'+note.version)); this.content.append(back);
        back.querySelector('button').onclick = () => this.closeNote();
        const metadata = element('p','remark-revision',note.asset+' · '+note.configuration+' · '+note.revision.slice(0,12));
        const navigation = element('div','capture-navigation');
        navigation.innerHTML = reviewButton('left','Capture précédente')+'<span></span>'+reviewButton('right','Capture suivante');
        navigation.querySelectorAll('button')[0].onclick = () => this.showCapture(Math.max(0,this.viewIndex-1)).catch(this.cell.app.notify);
        navigation.querySelectorAll('button')[1].onclick = () => this.showCapture(Math.min((note.views?.length || 1)-1,this.viewIndex+1)).catch(this.cell.app.notify);
        const text = element('div','remark-text'); this.field = element('textarea'); this.field.maxLength = 6000; this.field.value = note.text;
        this.field.ariaLabel = 'Texte de la remarque'; text.append(this.field);
        this.errorNode = element('p','save-error'); this.errorNode.hidden = true;
        const actions = element('div','inspector-actions');
        const save = element('button','save-note','Modifier');
        save.onclick = () => this.updateNote().catch(error => this.error(error));
        const remove = element('button','delete-note','Supprimer');
        remove.onclick = () => this.deleteNote().catch(error => this.error(error));
        actions.append(save,remove); this.content.append(metadata,navigation,text,this.errorNode,actions);
        for (const cell of this.cell.page.cells) cell.sourceMenu.updateLocks();
        await this.showCapture(0);
    }

    async showCapture(index) {
        const note = this.detail,view = (note.views || [note])[index];
        this.viewIndex = index;
        const image = new Image();
        image.src = await this.cell.app.api.mediaUrl(view.capture_url || note.capture_url);
        await image.decode();
        if (this.detail !== note || this.viewIndex !== index) return;
        this.cell.viewer.showDetail(image);
        this.content.querySelector('.capture-navigation span').textContent = (index+1)+' / '+(note.views?.length || 1);
    }

    closeNote() {
        this.detail = null; this.cell.viewer.closeDetail(); this.showNotes();
        for (const cell of this.cell.page.cells) cell.sourceMenu.updateLocks();
        this.cell.page.workspace.layout();
    }

    async updateNote() {
        const note = this.detail;
        this.setSaving(true);
        try {
            const snapshots = await Promise.all((note.views || [note]).map(async view => {
                const blob = await (await this.cell.app.api.request(view.capture_url || note.capture_url)).blob();
                const capture = await new Promise((resolve,reject) => {
                    const reader = new FileReader();
                    reader.onload = () => resolve(reader.result.split(',')[1]);
                    reader.onerror = () => reject(Error('Capture illisible.')); reader.readAsDataURL(blob);
                });
                return {...view,capture};
            }));
            const payload = note.views ? {...note,text:this.field.value,views:snapshots} : {...note,text:this.field.value,capture:snapshots[0].capture};
            const result = await this.cell.app.api.write('/api/remarks',payload);
            if (!result.saved) throw Error('Modification non confirmée.');
            this.closeNote(); await this.loadNotes();
        } finally { this.setSaving(false); }
    }

    async deleteNote() {
        const note = this.detail;
        const result = await this.cell.app.api.json('/api/remarks/'+note.id+'?version='+note.version,{method:'DELETE'});
        if (!result.deleted) throw Error('Suppression incomplète. Réessayez cette version.');
        this.closeNote(); await this.loadNotes();
    }

    error(error) {
        if (this.errorNode?.isConnected) { this.errorNode.textContent = error.message; this.errorNode.hidden = false; }
        else this.cell.app.notify(error);
    }

    dispose() { this.list?.dispose(); }
}
