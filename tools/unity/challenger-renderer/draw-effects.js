/* A small Canvas path sink for the original Shield, Parry, Turret and WingDrone drawings.
   The same state block can be replayed by the Windows player and the web verification. */
globalThis.Path2D = class {
    constructor(path) { this.path=path; }
};
(() => {
    const state=new Float32Array(drawingState);
    const colours=new Map();
    const scale=1/.82;
    function rgba(css,opacity) {
        let value=colours.get(css);
        if(value===undefined){
            if(!/^#[\da-f]{6}([\da-f]{2})?$/i.test(css))throw Error('Unsupported field colour '+css);
            const rgb=parseInt(css.slice(1,7),16),alpha=css.length===9?parseInt(css.slice(7,9),16):255;
            value=[rgb,alpha]; colours.set(css,value);
        }
        return (Math.round(value[1]*opacity)*0x1000000+value[0])>>>0;
    }
    class Canvas {
        constructor(){this.stack=[];this.reset();}
        reset(){this.matrix=[scale,0,0,scale,0,0];this.globalAlpha=1;this.lineWidth=1;this.lineCap='butt';this.lineJoin='miter';this.fillStyle=this.strokeStyle='#000000';this.path='';}
        save(){this.stack.push([this.matrix.slice(),this.globalAlpha,this.lineWidth,this.fillStyle,this.strokeStyle,this.lineCap,this.lineJoin]);}
        restore(){[this.matrix,this.globalAlpha,this.lineWidth,this.fillStyle,this.strokeStyle,this.lineCap,this.lineJoin]=this.stack.pop();}
        translate(x,y){const m=this.matrix;m[4]+=m[0]*x+m[2]*y;m[5]+=m[1]*x+m[3]*y;}
        rotate(t){const [a,b,c,d]=this.matrix,cos=Math.cos(t),sin=Math.sin(t);this.matrix[0]=a*cos+c*sin;this.matrix[1]=b*cos+d*sin;this.matrix[2]=c*cos-a*sin;this.matrix[3]=d*cos-b*sin;}
        scale(x,y){const m=this.matrix;m[0]*=x;m[1]*=x;m[2]*=y;m[3]*=y;}
        beginPath(){this.path='';}
        moveTo(x,y){this.path+='M'+x+' '+y;}
        lineTo(x,y){this.path+='L'+x+' '+y;}
        arc(x,y,r,start,end){if(end-start<2*Math.PI-.00001)throw Error('Expected a complete field disc');this.path+='M'+(x-r)+' '+y+'a'+r+' '+r+' 0 1 0 '+(2*r)+' 0a'+r+' '+r+' 0 1 0 '+(-2*r)+' 0Z';}
        fill(path){paintAffine(path?.path??this.path,rgba(this.fillStyle,this.globalAlpha),0,0,...this.matrix,!path,0,0);}
        stroke(path){paintAffine(path?.path??this.path,0,rgba(this.strokeStyle,this.globalAlpha),this.lineWidth,...this.matrix,!path,Number(this.lineCap==='round'),Number(this.lineJoin==='round'));}
    }
    const canvas=new Canvas(), origin={x:0,y:0};
    globalThis.drawChallenger=function(){
        beginInk(0,0);canvas.reset();
        if(state[1]===0){
            ArenaEffects.shield(canvas,{open:state[2],kick:state[3],impact:state[4]},origin);
            ArenaEffects.reflector(canvas,{open:state[5],kick:state[6],impact:state[7]},origin,state[8]);
        } else if(state[1]===1){
            ArenaEffects.turret(canvas,{...origin,age:state[2],flash:state[3],angle:state[4]});
        } else {
            ArenaEffects.drone(canvas,{...origin,age:state[2],flash:state[3],angle:state[4],hullYaw:state[5]},state[6]?'attack':'defend');
        }
        state[39]=state[0];
    };
})();
