// Authored seconds, independent of screen refresh and preview speed.
export class AnimationTimeline {
    constructor(clip) {
        this.clip = clip;
        this.time = 0;
        this.index = 0;
        this.duration = clip.steps.reduce((total, step) => total + (step.duration || 0), 0);
    }

    seek(index) {
        this.index = Math.max(0, Math.min(this.clip.steps.length - 1, index));
        this.time = this.clip.steps.slice(0, this.index).reduce((total, step) => total + (step.duration || 0), 0);
    }

    advance(seconds) {
        if (this.clip.mode === 'hold') return false;
        this.time += seconds;
        if (this.clip.mode === 'loop') this.time %= this.duration;
        else this.time = Math.min(this.duration, this.time);
        let end = 0;
        this.index = this.clip.steps.length - 1;
        for (let index = 0; index < this.clip.steps.length; index++) {
            end += this.clip.steps[index].duration;
            if (this.time < end - 1e-9) { this.index = index; break; }
        }
        if (this.clip.mode === 'loop' && this.duration - this.time < 1e-9) this.seek(0);
        return this.clip.mode === 'loop' || this.time < this.duration;
    }

    get cadence() {
        if (!this.duration) return null;
        const first = this.clip.steps[0].duration;
        return this.clip.steps.every(step => Math.abs(step.duration - first) < 1e-9) ? 1 / first : null;
    }
}
