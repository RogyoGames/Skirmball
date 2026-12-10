import {between, heading} from '../athlete.js';
/* Authored overhead poses. Each row is a drawing key, in contact time.
   The sole stays on the court; articulation above it can change at any time. */
const TrialLocomotion = (() => {
  const clamp = (x, a = 0, b = 1) => Math.min(b, Math.max(a, x));
  const mix = (a, b, t) => a + (b - a) * t;
  const wrap = a => Math.atan2(Math.sin(a), Math.cos(a));

  // Shape-preserving Hermite curves keep the compression and release distinct.
  // A local extremum has a horizontal tangent; adjoining keys share a tangent.
  function drawingTrack(rows) {
    const slopes = rows.map((row, i) => row.map((v, j) => {
      if (!j || !i || i === rows.length - 1) return 0;
      const prev = rows[i - 1], next = rows[i + 1];
      const a = (v - prev[j]) / (row[0] - prev[0]);
      const b = (next[j] - v) / (next[0] - row[0]);
      return a * b > 0 ? 2 * a * b / (a + b) : 0;
    }));
    const segments = rows.slice(0, -1).map((start, i) => {
      const end = rows[i + 1];
      return {
        start, endTime: end[0], width: end[0] - start[0],
        delta: end.map((value, j) => value - start[j]),
        slopeIn: slopes[i], slopeOut: slopes[i + 1]
      };
    });
    return function sample(phase, result) {
      let i = 0;
      while (i < segments.length - 1 && phase > segments[i].endTime) i++;
      const segment = segments[i];
      const t = clamp((phase - segment.start[0]) / segment.width), v = 1 - t;
      const ease = t * t * (3 - 2 * t), tangentScale = segment.width * t * v;
      const {start, delta, slopeIn, slopeOut} = segment;
      for (let j = 1; j < start.length; j++) {
        result[j - 1] = start[j] + delta[j] * ease
          + tangentScale * (v * slopeIn[j] - t * slopeOut[j]);
      }
      return result;
    };
  }

  // Contact, compression, single support, toe-off, fold, passing foot, reach.
  // Upper arm pitch in degrees (+ forward), elbow flexion, knee drive,
  // support compression, rear-edge boot fold, forward reach of the pelvis.
  // The arm travels opposite the leg on the same side.
  const walk = drawingTrack([
    [0, -26, 34, .12, .16, 0, .66], [.10, -24, 33, .24, .63, 0, .82],
    [.24, -10, 29, .15, .31, 0, .39], [.40, 13, 30, .08, .10, .03, -.34],
    [.57, 25, 39, .03, .04, .30, -.83], [.68, 23, 45, .34, 0, .65, -.59],
    [.79, 10, 42, .65, 0, .48, .05], [.91, -15, 36, .34, 0, .10, .56],
    [1, -26, 34, .12, .16, 0, .66]
  ]);
  const run = drawingTrack([
    [0, -34, 62, .28, .27, .04, .82], [.09, -29, 65, .43, .99, 0, 1],
    [.20, -8, 63, .28, .71, .04, .50], [.31, 18, 68, .10, .19, .20, -.35],
    [.43, 40, 76, .05, .02, .61, -.98], [.53, 42, 84, .39, 0, .98, -.87],
    [.64, 26, 82, .93, 0, .84, -.32], [.75, 4, 76, 1, 0, .46, .38],
    [.88, -24, 65, .62, .02, .13, .80], [1, -34, 62, .28, .27, .04, .82]
  ]);

  // Straight running: catch below the hip, push through the toe, then
  // fold the heel under the leg. The free elbow drives back as the knee
  // reaches forward, and opens on the return past the ribs.
  const forwardRun = drawingTrack([
    [0,-41,53,.28,.26,.03,.77], [.09,-36,56,.48,.96,0,.91],
    [.21,-10,52,.28,.65,.06,.47], [.33,21,59,.08,.14,.27,-.45],
    [.43,38,70,.06,0,.72,-.93], [.55,35,73,.53,0,1,-.82],
    [.65,21,68,.93,0,.83,-.25], [.76,-3,61,.96,0,.44,.41],
    [.88,-32,54,.59,.02,.12,.76], [1,-41,53,.28,.26,.03,.77]
  ]);

  // Vertical drawings along the free step. The walking toe brushes
  // past the support. Running folds early and unfolds on the approach.
  const walkFlight = drawingTrack([
    [0,0],[.12,.12],[.29,.49],[.50,.76],[.68,.59],[.85,.18],[1,0]
  ]);
  const runFlight = drawingTrack([
    [0,0],[.10,.13],[.23,.52],[.39,.95],[.51,1],[.66,.71],[.82,.26],[1,0]
  ]);

  // Inside lean, lateral shift of the belt, counterbalance of the outside
  // elbow, extra flexion at the outside knee, lead of the inside shoulder.
  const bend = drawingTrack([
    [0,0,0,0,0,0],[.22,.11,.14,.95,.08,.28],[.52,.245,.43,2.4,.20,.88],
    [.78,.32,.78,3.8,.33,1.52],[1,.37,1.0,4.4,.42,1.95]
  ]);
  // Gather / load / redirect / push / receive / release. All values return
  // to neutral, so entering from either support or cancelling a cut is legal.
  // [time, drop, weight over support, torso lean, elbow opening, knee load, twist]
  const cut = drawingTrack([
    [0,0,0,0,0,0,0],[.10,.37,.31,.05,.22,.35,.08],
    [.25,1,.96,.28,.96,.94,.65],[.40,.89,1,.70,1,1,1],
    [.54,.37,.36,1,.71,.56,.58],[.70,-.16,-.18,.72,.28,.14,.21],
    [.86,-.04,-.11,.25,.07,.02,.04],[1,0,0,0,0,0,0]
  ]);
  const legFields = ['arm','elbow','drive','load','fold','reach'];
  const legNames = ['Left','Right'].map(side => legFields.map(field => field + side));
  const restingCut = cut(1, []);
  const bodyFields = ['roll','belt','balanceArm','outsideKnee','shoulder','drop','shift','cutLean','openLeft','openRight','plantLeft','plantRight','twist'];
  const fields = [...bodyFields, ...legNames[0], ...legNames[1]];
  const neutral = () => Object.fromEntries(fields.map(key => [key,0]));
  const degrees = Math.PI / 180;

  class PosePlayer {
    constructor() {
      this.pose = neutral(); this.velocity = neutral(); this.target = neutral();
      this.walkKey = []; this.runKey = []; this.forwardKey = []; this.bendKey = []; this.cutKey = [];
      this.intent = null; this.cut = null;
      this.legTime = [null,null];
      this.legRate = [0,0];
    }
    readStick(body, heading, moving, dt) {
      if (!moving || body.aiming) { this.intent = null; this.cut = null; return; }
      if (this.intent === null) this.intent = heading;
      const change = wrap(heading - this.intent);
      // A quick sweep triggers the same entry as a flick. Continuous bends
      // settle into the curvature track. A counter-command can interrupt now.
      const continuingArc=body.curveStride>.6 && body.lastTravel!==null &&
        Math.abs(wrap(heading-body.lastTravel))<.45 && Math.sign(change)===Math.sign(body.pathTurn);
      if (Math.abs(change) > .89 && body.speed > 27 && !continuingArc) {
        const direction = Math.abs(change) > 3.04 ? body.turnSign : Math.sign(change);
        const outer = direction > 0 ? 0 : 1, other = 1 - outer;
        const feet = body.feet.feet;
        const support = !feet[outer].air ? outer : !feet[other].air ? other :
          (feet[0].air.age/feet[0].air.duration > feet[1].air.age/feet[1].air.duration ? 0 : 1);
        this.cut = {direction, support, age:0, goal:heading,
          duration:mix(.51,.39,body.run), strength:clamp(.65 + (Math.abs(change)-.89)*.32)};
        this.intent = heading;
      } else {
        this.intent += change * (-Math.expm1(-dt/.094));
        if (this.cut && Math.abs(wrap(heading-this.cut.goal)) > .72) this.cut = null;
      }
    }
    prepareSupport(body) {
      const e=this.cut;
      if (!e || e.age>e.duration*.52) return;
      const feet=body.feet.feet, outside=e.direction>0?0:1, shoe=feet[outside];
      if (!shoe.air) e.support=outside;
      else if (feet[e.support].air && !feet[1-e.support].air) e.support=1-e.support;
      // Gather the reaching shoe once, sufficiently late in its descent.
      // An interrupted gather inherits the position and tangent of that foot.
      if (!e.gathered && !body.pivot && shoe.air && !shoe.air.closing && !shoe.air.bracing) {
        const a=shoe.air;
        if (a.age/a.duration>.57 && a.duration-a.age>.074) {
          body.feet.finishLanding(body,outside);
          e.gathered=true;
        }
      }
    }
    advance(body, period, dt) {
      const t = this.target, moving = clamp(body.speed/42);
      const gait = body.run, contactEnd = mix(.57,.43,gait);
      const event = this.cut, amplitude = event ? event.strength : 0;
      const turn = event ? event.direction : 0;
      if (event && body.feet.feet[event.support].air && !body.feet.feet[1-event.support].air)
        event.support=1-event.support;
      const supportingFoot=event ? body.feet.feet[event.support] : null;
      const loaded=supportingFoot && !supportingFoot.air ? clamp(supportingFoot.contact/.042) : 0;
      const planted=event ? (event.support*2-1)*loaded : 0;
      bend(Math.abs(body.bank),this.bendKey);
      const cutPose = event ? cut(event.age/event.duration, this.cutKey) : restingCut;
      const [lean,belt,arm,knee,shoulder] = this.bendKey;
      const [drop,shift,redirect,open,load,twist] = cutPose;
      const sign = Math.sign(body.bank), banking = mix(.48,1,gait);
      t.roll = sign*lean*banking;
      t.belt = sign*belt*banking;
      t.balanceArm = sign*arm*banking; t.outsideKnee=sign*knee*banking;
      t.shoulder = sign*shoulder*banking;
      t.drop=drop*amplitude; t.shift=shift*planted*amplitude;
      t.cutLean=turn*redirect*amplitude; t.twist=turn*twist*amplitude;
      for (let i = 0; i < body.feet.feet.length; i++) {
        const foot = body.feet.feet[i], names = legNames[i];
        const side = i ? 'Right' : 'Left', outside = (i*2-1) === -turn;
        const air = foot.air;
        // A shortened catch keeps its incoming drawing phase. The foot
        // advances from that pose to contact instead of starting another swing.
        const flight = air ? mix(air.poseStart || 0,1,clamp(air.age/air.duration)) : 0;
        const phase = air ? mix(contactEnd,1,flight) :
          contactEnd*clamp(foot.contact/(period*(2-mix(.89,1.23,gait))));
        // An early catch can cut across several authored keys. Advance
        // the limb clock through them from its current drawing; changing
        // support must never rewind a wrist or skip a passing knee.
        if (this.legTime[i]===null || moving<.035) {
          this.legTime[i]=phase; this.legRate[i]=0;
        } else {
          const clock=this.legTime[i], error=phase-clock-Math.round(phase-clock);
          const base=1/(2*period);
          const wanted=clamp(base+error*10,0,base*1.72);
          this.legRate[i]=mix(this.legRate[i],wanted,-Math.expm1(-dt/.041));
          this.legTime[i]=(clock+dt*this.legRate[i])%1;
        }
        walk(this.legTime[i],this.walkKey); run(this.legTime[i],this.runKey);
        forwardRun(this.legTime[i],this.forwardKey);
        for (let j=0;j<names.length;j++) {
          const running=mix(this.runKey[j],this.forwardKey[j],body.forwardRun);
          t[names[j]]=moving*mix(this.walkKey[j],running,gait);
        }
        t['open'+side]=open*(outside?1:.30)*amplitude;
        t['plant'+side]=load*(event && i===event.support ? loaded : 0)*amplitude;
      }
      // Exact critically damped response carries both position and velocity
      // when keys, support legs or gestures change between simulation samples.
      const rate = 52, keep = Math.exp(-rate*dt);
      for (const name of fields) {
        const offset=this.pose[name]-t[name], velocity=this.velocity[name];
        const tail=velocity+rate*offset;
        this.pose[name]=t[name]+(offset+tail*dt)*keep;
        this.velocity[name]=(velocity-rate*tail*dt)*keep;
      }
      if (event) { event.age+=dt; if(event.age>=event.duration)this.cut=null; }
    }
  }
  function flight(t,gait,walkSample,runSample) {
    walkFlight(t,walkSample); runFlight(t,runSample);
    const height=mix(walkSample[0],runSample[0],gait);
    // Integrate an eased speed through the passing pose. This gives
    // both contacts zero speed and acceleration, with one continuous
    // carrying motion between them.
    const ramp=mix(.34,.30,gait), cruise=1/(1-ramp);
    const edge=Math.min(t,1-t);
    if(edge<ramp){
      const u=edge/ramp;
      const area=ramp*cruise*u*u*u*(1-.5*u);
      walkSample[0]=t<.5?area:1-area;
    }else walkSample[0]=cruise*(t-.5*ramp);
    walkSample[1]=height;
    return walkSample;
  }
  return  {PosePlayer,fields,flight,degrees};
})();

export {TrialLocomotion};
