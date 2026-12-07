// The sprite view owns pan/zoom, bounded contours and an aspect-preserving frozen image.
export class SpriteCanvas {
    constructor(canvas,changed) {
        this.canvas = canvas;
        this.context = canvas.getContext('2d');
        this.changed = changed;
        this.background = 'light';
        this.smoothing = true;
        this.color = '#ffe54d';
        this.shape = 'free';
        this.strokes = [];
        this.zoom = 1;
        this.offset = {x:0,y:0};
        this.pointers = new Map();
        this.observer = new ResizeObserver(() => this.resize());
        this.observer.observe(canvas);
        canvas.addEventListener('wheel',event => { event.preventDefault(); this.magnify(event.deltaY); },{passive:false});
        canvas.addEventListener('pointerdown',event => this.down(event));
        canvas.addEventListener('pointermove',event => this.move(event));
        canvas.addEventListener('pointerup',event => this.up(event));
        canvas.addEventListener('pointercancel',event => this.up(event));
        canvas.addEventListener('contextmenu',event => event.preventDefault());
        canvas.addEventListener('keydown',event => {
            if ((event.ctrlKey || event.metaKey) && event.key.toLowerCase() === 'z' && this.strokes.length) {
                event.preventDefault(); this.strokes.pop();
                if (!this.strokes.length) this.frozen = null;
                this.draw(); this.changed('stroke');
            }
            if (event.key === 'Home' && !this.frozen && !this.detail) { event.preventDefault(); this.reset(); }
        });
    }

    resize() {
        const ratio = Math.min(devicePixelRatio,4096/Math.max(1,this.canvas.clientWidth),4096/Math.max(1,this.canvas.clientHeight));
        this.canvas.width = Math.max(1,Math.round(this.canvas.clientWidth*ratio));
        this.canvas.height = Math.max(1,Math.round(this.canvas.clientHeight*ratio));
        this.draw();
    }

    setImage(image) {
        this.image = image;
        this.presentation = null;
        this.zoom = 1; this.offset = {x:0,y:0};
        this.strokes = []; this.frozen = this.detail = null;
        this.draw();
    }

    present(image,presentation) {
        this.image=image;this.presentation=presentation;this.draw();
    }

    reset() {
        if (this.frozen || this.detail) return;
        this.zoom = 1; this.offset = {x:0,y:0};
        this.draw(); this.changed('view');
    }

    framing() { return {zoom:this.zoom,offset:{...this.offset}}; }
    setFraming(state) {
        if (this.frozen || this.detail) return;
        this.zoom = state.zoom; this.offset = {...state.offset}; this.draw();
    }

    magnify(delta) {
        if (this.frozen || this.detail || !this.image) return;
        this.zoom = Math.min(32,Math.max(.1,this.zoom*Math.exp(-delta*.001)));
        this.draw(); this.changed('view');
    }

    point(event) {
        const box = this.canvas.getBoundingClientRect();
        const point = [(event.clientX-box.left)/box.width,(event.clientY-box.top)/box.height];
        if (!this.frozen) return point.map(value => Math.max(0,Math.min(1,value)));
        const bounds = this.frozenBounds(this.frozen.canvas);
        return [(point[0]*this.canvas.width-bounds.x)/bounds.width,(point[1]*this.canvas.height-bounds.y)/bounds.height]
            .map(value => Math.max(0,Math.min(1,value)));
    }

    down(event) {
        if (!this.image || this.detail || ![0,1,2].includes(event.button)) return;
        event.preventDefault();
        this.canvas.focus({preventScroll:true});
        this.canvas.setPointerCapture(event.pointerId);
        this.pointers.set(event.pointerId,{x:event.clientX,y:event.clientY});
        const drawing = this.annotating && event.button === 0 && !event.shiftKey;
        if (drawing && this.pointers.size === 1 && this.strokes.length < 64) {
            if (!this.frozen) {
                const capture = document.createElement('canvas');
                capture.width = this.canvas.width; capture.height = this.canvas.height;
                capture.getContext('2d').drawImage(this.canvas,0,0);
                this.frozen = {canvas:capture,view:this.view()};
                this.changed('freeze');
            }
            this.origin = this.point(event);
            this.stroke = {color:this.color,points:[this.origin]};
            this.strokes.push(this.stroke);
            this.strokePointer = event.pointerId;
        } else if (this.pointers.size === 2 && !this.frozen) {
            const [a,b] = [...this.pointers.values()];
            this.pinch = Math.hypot(a.x-b.x,a.y-b.y);
        }
    }

    move(event) {
        const previous = this.pointers.get(event.pointerId);
        if (!previous) return;
        this.pointers.set(event.pointerId,{x:event.clientX,y:event.clientY});
        if (this.stroke && this.strokePointer === event.pointerId) {
            const point = this.point(event);
            if (this.shape === 'rectangle') this.stroke.points = [this.origin,[point[0],this.origin[1]],point,[this.origin[0],point[1]]];
            else if (this.shape === 'ellipse') {
                const center = [(this.origin[0]+point[0])/2,(this.origin[1]+point[1])/2];
                this.stroke.points = Array.from({length:48},(_,i) => [
                    center[0]+Math.abs(point[0]-this.origin[0])/2*Math.cos(i/48*Math.PI*2),
                    center[1]+Math.abs(point[1]-this.origin[1])/2*Math.sin(i/48*Math.PI*2)]);
            } else if (this.stroke.points.length < 3000) this.stroke.points.push(point);
        } else if (!this.frozen) {
            if (this.pointers.size === 2) {
                const [a,b] = [...this.pointers.values()],distance = Math.hypot(a.x-b.x,a.y-b.y);
                if (this.pinch && distance > 1) this.zoom = Math.min(32,Math.max(.1,this.zoom*distance/this.pinch));
                this.pinch = distance;
            } else {
                this.offset.x += (event.clientX-previous.x)/this.canvas.clientWidth;
                this.offset.y += (event.clientY-previous.y)/this.canvas.clientHeight;
            }
            this.changed('view');
        }
        this.draw();
    }

    up(event) {
        this.pointers.delete(event.pointerId); this.pinch = null;
        if (this.canvas.hasPointerCapture(event.pointerId)) this.canvas.releasePointerCapture(event.pointerId);
        if (event.pointerId !== this.strokePointer) return;
        if (this.stroke?.points.length < 3) this.strokes.pop();
        this.stroke = null;
        if (!this.strokes.length) this.frozen = null;
        this.draw(); this.changed('stroke');
    }

    clearStrokes() { this.strokes = []; this.stroke = this.frozen = null; this.draw(); }
    showDetail(image) { this.detail = image; this.draw(); }
    closeDetail() { this.detail = null; this.draw(); }

    frozenBounds(image) {
        const scale = Math.min(this.canvas.width/image.width,this.canvas.height/image.height);
        return {x:(this.canvas.width-image.width*scale)/2,y:(this.canvas.height-image.height*scale)/2,
            width:image.width*scale,height:image.height*scale};
    }

    draw() {
        const ctx = this.context,width = this.canvas.width,height = this.canvas.height;
        ctx.fillStyle = this.background === 'dark' ? '#20282c' : '#d5ddd8'; ctx.fillRect(0,0,width,height);
        const frozen = this.detail || this.frozen?.canvas;
        if (frozen) {
            const box = this.frozenBounds(frozen);
            ctx.drawImage(frozen,box.x,box.y,box.width,box.height);
            if (!this.detail) { ctx.save(); ctx.translate(box.x,box.y); this.paintStrokes(ctx,box.width,box.height); ctx.restore(); }
            return;
        }
        if (this.background === 'checker') {
            const step = 20*Math.min(devicePixelRatio,2);
            ctx.fillStyle = '#bdc8c1';
            for (let y=0;y<height;y+=step) for (let x=0;x<width;x+=step)
                if ((Math.round(x/step)+Math.round(y/step))%2) ctx.fillRect(x,y,step,step);
        }
        if (!this.image) {
            ctx.fillStyle = '#52635a'; ctx.textAlign = 'center';
            ctx.font = (12*Math.min(devicePixelRatio,2))+'px "Segoe UI",system-ui';
            ctx.fillText('Choisir un asset avec les sélecteurs ou le dossier',width/2,height/2);
            return;
        }
        const scale = Math.min(width/this.image.width,height/this.image.height)*.72*this.zoom;
        const x=(width-this.image.width*scale)/2+this.offset.x*width;
        const y=(height-this.image.height*scale)/2+this.offset.y*height;
        ctx.imageSmoothingEnabled = this.smoothing;
        if(this.presentation?.ghost){ctx.save();ctx.globalAlpha=.23;ctx.drawImage(this.presentation.ghost,x,y,this.image.width*scale,this.image.height*scale);ctx.restore();}
        ctx.drawImage(this.image,x,y,this.image.width*scale,this.image.height*scale);
        if(this.presentation?.showPivot){
            const px=x+this.presentation.pivot[0]*this.image.width*scale,py=y+this.presentation.pivot[1]*this.image.height*scale;
            ctx.save();ctx.lineWidth=2;ctx.strokeStyle='#dd3055';ctx.beginPath();ctx.moveTo(px-8,py);ctx.lineTo(px+8,py);ctx.moveTo(px,py-8);ctx.lineTo(px,py+8);ctx.stroke();ctx.restore();
        }
    }

    paintStrokes(ctx,width,height) {
        ctx.lineWidth = 2*Math.min(devicePixelRatio,2);
        for (const stroke of this.strokes) {
            ctx.strokeStyle = stroke.color; ctx.beginPath();
            stroke.points.forEach(([x,y],index) => index ? ctx.lineTo(x*width,y*height) : ctx.moveTo(x*width,y*height));
            ctx.closePath(); ctx.stroke();
        }
    }

    snapshot() {
        const capture = document.createElement('canvas');
        capture.width = this.frozen.canvas.width; capture.height = this.frozen.canvas.height;
        const ctx = capture.getContext('2d'); ctx.drawImage(this.frozen.canvas,0,0);
        this.paintStrokes(ctx,capture.width,capture.height);
        return {capture:capture.toDataURL('image/png').split(',')[1],contours:structuredClone(this.strokes),view:structuredClone(this.frozen.view)};
    }

    view() {
        return {projection:'2d',viewport:{width:this.canvas.width,height:this.canvas.height},
            zoom:this.zoom,offset:{...this.offset},background:this.background,smoothing:this.smoothing,...this.presentation?.review};
    }

    dispose() { this.observer.disconnect(); }
}
