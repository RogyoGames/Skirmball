import {CapacityPoses} from './capacity-poses.js';
/* Equipment has its own carry arc and two grip sockets, expressed in the
   soldier's overhead drawing coordinates. The feet keep their own clock. */
const TrialEquipment = (() => {
  const smooth = value => {
    const t = Math.min(1, Math.max(0, value));
    return t * t * (3 - 2 * t);
  };
  const windowWeight = (phase, start, end) => smooth((phase - start) / (end - start));
  const mix = (a, b, t) => a.map((v, i) => v + (b[i] - v) * t);
  function offset(origin, local, angle) {
    const c = Math.cos(angle), s = Math.sin(angle);
    return [origin[0] + local[0] * c - local[1] * s, origin[1] + local[0] * s + local[1] * c];
  }

  const backSocket = [-.8, 8.0];
  const handoverSeconds = 4 / 60;
  const profiles = CapacityPoses.profiles;
  // The retainer crosses the receiver at the same place on the suit.
  // A longer barrel moves the handgrip back along the rifle rail.
  function rifleMount(gripShift) {
    const {dockAngle, via} = profiles.rifle;
    return {socket: offset(backSocket, [0, gripShift], dockAngle), via, angle: dockAngle};
  }
  const backMounts = {
    rifle: rifleMount(0), grenade: rifleMount(-1), sniper: rifleMount(6),
    pistol: {socket: [6.8, 7.8], via: [19, 15], angle: -1.98}
  };
  const triggerItems = new Set(['rifle', 'pistol', 'sniper', 'grenade']);
  // Forward reach in drawing units. The short pistol clears the shoulder;
  // the rifle stays close enough to seat its stock against the suit.
  const drawnReach = {rifle: 2, pistol: 3.8};

  class Carry {
    constructor(item = 'rifle') {
      this.item = item;
      this.handPhase = Number(Boolean(profiles[item].support));
      this.sprinting = false;
      this.phase = 0;
      this.velocity = 0;
    }
    get twoHanded() { return smooth(this.handPhase); }
    update(strength, dt) {
      if (strength >= .94) this.sprinting = true;
      if (strength <= .84) this.sprinting = false;
      const profile = profiles[this.item];
      // Selecting a capacity changes the payload immediately. Only the hands take time to settle.
      const step = dt / handoverSeconds;
      this.handPhase = profile.support ? Math.min(1,this.handPhase+step) : Math.max(0,this.handPhase-step);
      const goal = this.sprinting ? 1 : 0;
      if (this.phase === goal) { this.velocity = 0; return; }
      // A reversal preserves the grip's position and brakes its current
      // velocity before moving back along the same authored gesture.
      const speed = goal ? 1 / profile.stowTime : -1 / profile.drawTime;
      this.velocity += (speed - this.velocity) * (1 - Math.exp(-dt / .028));
      this.phase = Math.min(1, Math.max(0, this.phase + this.velocity * dt));
    }
    get available() { return !this.sprinting && this.phase <= .015; }
  }

  function elbowTo(arm, wrist, side, chestYaw) {
    const dx = wrist[0] - arm.shoulder[0], dy = wrist[1] - arm.shoulder[1];
    const distance = Math.hypot(dx, dy) || 1;
    // The projected elbow stays outside the rib cage; its vertical bend
    // absorbs the shortening when the hand passes beside the shoulder.
    const bend = Math.sqrt(Math.max(0, 10.4 ** 2 - (distance * .5) ** 2));
    const middle = [arm.shoulder[0] + dx * .5, arm.shoulder[1] + dy * .5];
    return offset(middle, [side * bend * .78, bend * .50], chestYaw);
  }

  // Place the elbow beside the shoulder-to-grip line in the overhead drawing.
  // When recoil shortens the reach, the elbow drops in depth: its projection
  // narrows too, so the gun never folds the forearm back onto the upper arm.
  function triggerElbow(shoulder, wrist, ready, twoHandedGrip) {
    const upper = 10.4, lower = 10;
    const dx = wrist[0] - shoulder[0], dy = wrist[1] - shoulder[1];
    const reach = Math.hypot(dx, dy);
    if (reach === 0) return shoulder.slice();
    if (reach >= upper + lower) return mix(shoulder, wrist, upper / reach);
    const along = Math.max(reach - lower, Math.min(upper, reach * (.42 + .07 * ready)));
    const available = Math.min(upper ** 2 - along ** 2, lower ** 2 - (reach - along) ** 2);
    const spreadRatio = (twoHandedGrip ? .455 : .51) - .065 * ready;
    const spread = Math.min(Math.sqrt(Math.max(0, available)), 6.4 * Math.tanh(spreadRatio * reach / 6.4));
    return [shoulder[0] + (along * dx - spread * dy) / reach,
      shoulder[1] + (along * dy + spread * dx) / reach];
  }

  function place(pose, body) {
    const {chest, chestYaw, hip, pelvisYaw, arms} = body;
    const item = pose.item || 'rifle', profile = profiles[item];
    const phase = pose.carryPhase || 0;
    const travel = windowWeight(phase, 0, .76);
    const release = windowWeight(phase, .76, 1);
    const right = arms[1], left = arms[0];
    const twoHanded = pose.twoHanded ?? Number(Boolean(profile.support));
    const lift = .55 * pose.gesture.shoulder * (1 - pose.ready);
    const low = Math.max(pose.braced||0,pose.tuck||0);
    const action=pose.action || [0,0,0,0];
    const frontGrip = offset(chest,[profile.grip[0]+action[0],profile.grip[1]+lift+action[1]],pose.twist);
    const hand = mix(right.wrist, frontGrip, profile.support ? twoHanded : .72);
    const carried = mix(hand,offset(chest,[10.7,-3.6],chestYaw),low*.82);
    const rifleAngle = pose.twist - .14 * (1 - pose.ready);
    const startAngle = body.weaponAngle + (rifleAngle - body.weaponAngle) * twoHanded + low*.70 + action[2];
    const mount = backMounts[item];
    const onShoulder = item === 'pistol';
    const mountYaw = onShoulder ? chestYaw : pelvisYaw;
    const dock = offset(onShoulder ? chest : hip, mount?.socket ?? backSocket, mountYaw);
    const via = offset(chest, mount?.via ?? profile.via, chestYaw);
    const carryGrip = mix(mix(carried, via, travel), mix(via, dock, travel), travel);
    const turning = travel + (windowWeight(phase, .16, .76) - travel) * twoHanded;
    const weaponAngle = startAngle + (mountYaw + (mount?.angle ?? profile.dockAngle) - startAngle) * turning;
    const onTrigger = triggerItems.has(item) ? 1 - windowWeight(phase, 0, .60) : 0;
    const reach = (drawnReach[item] || 0) * onTrigger;
    const grip = reach ? offset(carryGrip, [0, -reach], weaponAngle) : carryGrip;
    // Release the fore-end first. The trigger hand stays attached all the
    // way to the clip, then catches the already-running opposite-leg swing.
    const supportWeight = twoHanded * (1 - windowWeight(phase, 0, .25));
    if (supportWeight > 0) {
      // The rifle slides through the support palm by the same small distance.
      // The left arm keeps its reach as the right hand brings the stock forward.
      const fore = offset(carryGrip, profile.support ?? profiles.rifle.support, weaponAngle);
      const constrained = elbowTo(left, fore, -1, chestYaw);
      left.elbow = mix(left.elbow, constrained, supportWeight);
      left.wrist = mix(left.wrist, fore, supportWeight);
    }
    const freeGuide = Math.max(travel,low);
    const guide = freeGuide + (1-freeGuide)*(profile.support ? twoHanded : .72);
    right.wrist = mix(grip, right.wrist, release);
    right.triggerWeight = onTrigger;
    if (onTrigger < 1) {
      right.elbow = mix(right.elbow, elbowTo(right, grip, 1, chestYaw), guide * (1 - release));
    }
    if (onTrigger > 0) {
      // Let the glove read slightly farther up the receiver when drawn.
      // It slides back to the carry socket before the weapon reaches the back.
      right.wrist = offset(right.wrist, [0, -1.6 * onTrigger], weaponAngle);
      const bent = triggerElbow(right.shoulder, right.wrist, pose.ready, Boolean(profile.support));
      right.elbow = onTrigger === 1 ? bent : mix(right.elbow, bent, onTrigger);
    }
    const drawnMuzzle=profile.muzzle;
    return {grip, weaponAngle, release, supportWeight, item, travel, muzzle: offset(grip, drawnMuzzle, weaponAngle),
      holster: onShoulder ? {grip: dock, angle: mountYaw + mount.angle} : null};
  }

  return  {Carry, profiles, place, windowWeight};
})();

export {TrialEquipment};
