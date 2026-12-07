import {drawFrame} from './SpriteFrame.js';
// Compose delivered images at their authored pivots, with one optional held asset.
export class SpriteComposition {
    constructor(configuration, frames, images, equipment) {
        this.configuration = configuration;
        this.images = images;
        this.equipment = equipment;
        if(equipment){
            const image=equipment.image,frame=equipment.frame,surface=document.createElement('canvas');surface.width=frame.width;surface.height=frame.height;
            const context=surface.getContext('2d');drawFrame(context,image,frame,0,0);
            const pixels=context.getImageData(0,0,frame.width,frame.height).data;
            let minX=frame.width,minY=frame.height,maxX=0,maxY=0;
            for(let y=0;y<frame.height;y++)for(let x=0;x<frame.width;x++)if(pixels[(y*frame.width+x)*4+3]){
                minX=Math.min(minX,x);minY=Math.min(minY,y);maxX=Math.max(maxX,x+1);maxY=Math.max(maxY,y+1);
            }
            equipment.bounds=maxX?[minX,minY,maxX,maxY]:[0,0,0,0];
        }
        let left = 0, top = 0, right = 1, bottom = 1;
        for (const frame of frames) {
            const x = -frame.pivot[0] * frame.width, y = -frame.pivot[1] * frame.height;
            const points = [[x,y],[x+frame.width,y+frame.height]];
            const transform = this.transform(frame);
            if (transform) {
                const {frame:equipmentFrame, pivot} = equipment;
                for (const px of [equipment.bounds[0],equipment.bounds[2]]) for (const py of [equipment.bounds[1],equipment.bounds[3]]) {
                    const dx = (px-pivot[0]*equipmentFrame.width)*transform.scale;
                    const dy = (py-pivot[1]*equipmentFrame.height)*transform.scale;
                    points.push([transform.x + dx*Math.cos(transform.angle)-dy*Math.sin(transform.angle),
                        transform.y + dx*Math.sin(transform.angle)+dy*Math.cos(transform.angle)]);
                }
            }
            for (const [px,py] of points) { left=Math.min(left,px); top=Math.min(top,py); right=Math.max(right,px); bottom=Math.max(bottom,py); }
        }
        this.left = Math.floor(left); this.top = Math.floor(top);
        const width = Math.ceil(right)-this.left, height = Math.ceil(bottom)-this.top;
        if (width > 8192 || height > 8192) throw Error('Composition trop grande pour la prévisualisation.');
        this.canvas = document.createElement('canvas'); this.canvas.width=width; this.canvas.height=height;
        this.ghost = document.createElement('canvas'); this.ghost.width=width; this.ghost.height=height;
        this.pivot = [-this.left/width,-this.top/height];
    }

    transform(frame) {
        const socket = frame.socket, equipment = this.equipment;
        if (!socket || !equipment || socket.type !== equipment.configuration.attachment.type) return null;
        return {x:(socket.position[0]-frame.pivot[0])*frame.width,
            y:(socket.position[1]-frame.pivot[1])*frame.height, angle:socket.rotation,
            scale:this.configuration.pixelsPerUnit/equipment.configuration.pixelsPerUnit};
    }

    paint(canvas, frame) {
        const context = canvas.getContext('2d');
        context.clearRect(0,0,canvas.width,canvas.height);
        context.save(); context.translate(-this.left,-this.top);
        drawFrame(context,this.images.get(frame.id),frame,-frame.pivot[0]*frame.width,-frame.pivot[1]*frame.height);
        const transform = this.transform(frame);
        if (transform) {
            context.translate(transform.x,transform.y); context.rotate(transform.angle); context.scale(transform.scale,transform.scale);
            const {image,pivot,frame:equipmentFrame} = this.equipment;
            drawFrame(context,image,equipmentFrame,-pivot[0]*equipmentFrame.width,-pivot[1]*equipmentFrame.height);
        }
        context.restore();
    }

    render(frame, previous) {
        this.paint(this.canvas,frame);
        if (previous) this.paint(this.ghost,previous);
        return this.canvas;
    }
}
