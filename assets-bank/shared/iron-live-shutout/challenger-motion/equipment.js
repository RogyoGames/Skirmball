/* Equipment has its own carry arc and two grip sockets, expressed in the
   soldier's overhead drawing coordinates. The feet keep their own clock. */
(() => {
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
    const dock = offset(hip, backSocket, pelvisYaw);
    const via = offset(chest, profile.via, chestYaw);
    const grip = mix(mix(carried, via, travel), mix(via, dock, travel), travel);
    const turning = travel + (windowWeight(phase, .16, .76) - travel) * twoHanded;
    const weaponAngle = startAngle + (pelvisYaw + profile.dockAngle - startAngle) * turning;
    // Release the fore-end first. The trigger hand stays attached all the
    // way to the clip, then catches the already-running opposite-leg swing.
    const supportWeight = twoHanded * (1 - windowWeight(phase, 0, .25));
    if (supportWeight > 0) {
      const fore = offset(grip, profile.support ?? profiles.rifle.support, weaponAngle);
      const constrained = elbowTo(left, fore, -1, chestYaw);
      left.elbow = mix(left.elbow, constrained, supportWeight);
      left.wrist = mix(left.wrist, fore, supportWeight);
    }
    const freeGuide = Math.max(travel,low);
    const guide = freeGuide + (1-freeGuide)*(profile.support ? twoHanded : .72);
    right.elbow = mix(right.elbow, elbowTo(right, grip, 1, chestYaw), guide * (1 - release));
    right.wrist = mix(grip, right.wrist, release);
    const drawnMuzzle=profile.muzzle;
    return {grip, weaponAngle, release, supportWeight, item, travel, muzzle: offset(grip, drawnMuzzle, weaponAngle)};
  }

  globalThis.TrialEquipment = {Carry, profiles, place, windowWeight};
})();
