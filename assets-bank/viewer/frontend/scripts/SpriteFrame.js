// Atlas cropping is a delivery detail; all placement uses the original frame canvas.
export function drawFrame(context, image, frame, x, y, width=frame.width, height=frame.height) {
    if (!frame.rect) { context.drawImage(image,x,y,width,height); return; }
    const [sx,sy,sw,sh]=frame.rect, [ox,oy]=frame.offset;
    const scaleX=width/frame.width, scaleY=height/frame.height;
    context.drawImage(image,sx,sy,sw,sh,x+ox*scaleX,y+oy*scaleY,sw*scaleX,sh*scaleY);
}

export async function framePreview(api, frame, {trim = false} = {}) {
    if (!frame.rect) return api.mediaUrl(frame.url);
    const image=await api.image(frame.url), canvas=document.createElement('canvas');
    const width=trim ? frame.rect[2] : frame.width, height=trim ? frame.rect[3] : frame.height;
    const scale=Math.min(1,192/Math.max(width,height));
    canvas.width=Math.max(1,Math.round(width*scale));
    canvas.height=Math.max(1,Math.round(height*scale));
    const context=canvas.getContext('2d');
    if (trim) context.drawImage(image,...frame.rect,0,0,canvas.width,canvas.height);
    else drawFrame(context,image,frame,0,0,canvas.width,canvas.height);
    return canvas.toDataURL('image/png');
}
