/* One set of tool contours for the glove, belt and harness. Local +Y is the outlet. */
const SuitHardware = (() => {
  const edge='#354647',lightRim='#62756b';
  function vial(emit,charge=1,pulse=0,tilt=0){
    const p=(d,fill,w=1.05,stroke=edge)=>emit(d,fill,stroke,w,0,0,0);
    // Shock-absorbing horseshoe, sealed glass shoulder and threaded ivory cap.
    p('M-3.8 -4.1 Q-5.2 -3.4 -5 0 L-4.5 4.8 Q-4.2 7.3 -.9 7.7 H1.1 Q4.6 7.4 4.8 4.1 L5 -.5 Q5.1 -3.7 3.4 -4.1 L3 4.3 Q.4 6.3 -2.9 4.3Z','#718277');
    p('M-2.2 -6 H2.2 V-4.7 C4.2 -3.5 4 -1 3.9 .8 L3.6 3.9 Q3.3 6.4 0 6.4 Q-3.4 6.4 -3.6 3.7 L-3.9 -.7 Q-4.1 -3.2 -2.2 -4.7Z','#e2edcb');
    const y=3.4-5.7*Math.max(0,Math.min(1,charge)),sway=Math.max(-.55,Math.min(.55,tilt));
    p('M-2.95 '+(y+sway)+' Q0 '+(y+.7)+' 2.95 '+(y-sway)+' L2.7 3.6 Q2.45 5.2 0 5.3 Q-2.5 5.2 -2.7 3.5Z',pulse>.6?'#a7d978':'#89c16e',0);
    p('M-2.25 -2.2 Q-2.7 -.4 -2.25 1.6','none',.78,'#fbfff0');
    p('M-2.8 -7.5 Q0 -8.3 2.8 -7.5 Q3.45 -6.5 2.8 -5.3 Q0 -4.75 -2.85 -5.3 Q-3.5 -6.4 -2.8 -7.5Z','#dedbc0',.85);
    p('M-3.65 3.8 Q-.5 5 3.6 3.7','none',.8,lightRim);
  }
  function turbine(emit,thrust=0,motion=0){
    const p=(d,fill,w=1.05,stroke=edge)=>emit(d,fill,stroke,w,0,0,0);
    if(thrust>.02){
      for(const side of [-1,1]){
        const plume=thrust*(7+4*motion);
        emit('M-1.6 0 C-2.1 3 -.9 '+(plume*.9)+' .4 '+plume+' Q2.1 '+(plume*.46)+' 1.5 0Z','#f3ac66','#c99061',.5,side*3.4,4.7,-side*.12);
        emit('M-.85 0 Q-.9 2 .12 '+(plume*.62)+' Q1.1 2.1 .85 0Z','#fff0b5',edge,0,side*3.4,4.7,-side*.12);
      }
    }
    p('M-6.2 1.1 C-8.1 -1.6 -6.3 -5.1 -3.9 -6.3 C-1.2 -7.7 3.8 -7 5.8 -4.6 Q8.1 -1.8 6.3 1.8 L5.3 5.1 Q4.9 6.2 3.5 6.3 L2.2 6.2 Q1.1 5.8 .8 4.2 Q0 3.2 -.8 4.2 L-1.5 5.6 Q-2.2 6.7 -4.1 6.2 Q-5.5 5.9 -5.7 4.1Z','#8a735f',1.25);
    p('M-5.9 -1.6 C-5.8 -5.2 -2.9 -6.4 .4 -6.1 C4.1 -6 6.1 -4.1 6 -1.4 C5.8 .95 3.6 2 1.8 1.8 L-1.1 1.3 Q-3.1 1.1 -4.3 2.1 Q-6 1.2 -5.9 -1.6Z','#e8a264');
    p('M-3.9 -2.9 C-3.2 -4.8 .8 -5.1 2.6 -3.8 Q3.4 -2.8 2.4 -2 Q.8 -.8 -2.4 -1.1 Q-4.4 -1.3 -3.9 -2.9Z','#53665f',.78);
    p('M-2.7 -2.6 Q-.8 -3.7 1.3 -3.15','none',.8,thrust>.1?'#ffe4a3':'#b8c2ac');
    p('M-5.15 3.55 Q-3.4 3.22 -1.9 4.1 M2 4.2 Q3.55 3.4 5.2 3.6','none',1.05);
    p('M-4.55 4.9 Q-3.55 4.7 -2.8 5 M2.8 5 Q3.65 4.7 4.55 4.9','none',.78,'#f3c591');
  }
  function switchPad(emit,accent){
    emit('M-2.5 -2.4 Q0 -4.1 2.9 -2.2 Q4 .5 2.4 3 Q0 4.5 -2.4 2.8 Q-3.5 .4 -2.5 -2.4Z','#647673',edge,1,0,0,0);
    emit('M-1.3 -.9 Q0 -1.9 1.7 -.8 Q1.8 .6 .8 1 Q-.8 1.7 -1.4 .5Z',accent,edge,.45,0,0,0);
  }
  return {vial,turbine,switchPad};
})();

export {SuitHardware};
