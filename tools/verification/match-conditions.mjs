import {profiles, simulatedPlayerLinks} from './loopback-link.mjs';

// Each entry controls eight independent UDP routes. Seat 7 is the on-screen player by default.
// Latency and jitter are one-way milliseconds. Loss, duplication and reordering are per datagram.
const clean = profiles.clean;
const reference = profiles.pessimistic;
const good = {latency:[12], jitter:3};
const degraded = {latency:[65], jitter:18, loss:.015};
const severe = {latency:[145], jitter:35, loss:.05, burst:true, duplicate:.015, reorder:.06};
const firstSeven = simulatedPlayerLinks.slice(0, 7);
const all = link => Array(8).fill(link);
const observer = link => [...firstSeven, link];

export const matchConditions = {
    'clean': all(clean),
    'accepted-eight': [...Array(7).fill(reference), clean],
    'pessimistic': all(reference),
    'mixed-eight': simulatedPlayerLinks,
    'observer-degraded': observer(degraded),
    'observer-severe': observer(severe),
    'observer-uplink': observer({up:severe, down:good}),
    'observer-downlink': observer({up:good, down:severe}),
    'observer-jitter': observer({latency:[65], jitter:60}),
    'observer-bursts': observer({latency:[35], jitter:4, burst:true}),
    'severe-eight': all(profiles['severe-eight']),
};

// The archived endless practice named "pessimistic" gave the physical eighth seat a clean route.
export function eightPlayerRoutes(name, legacyEndless = false) {
    if (legacyEndless && name === 'pessimistic') return matchConditions['accepted-eight'];
    if (Object.hasOwn(matchConditions, name)) return matchConditions[name];
    return Object.hasOwn(profiles, name) ? all(profiles[name]) : undefined;
}

export function describeRoute(route, seat) {
    function direction(settings) {
        return {latencyMs:settings.latency[seat % settings.latency.length], jitterMs:settings.jitter ?? 0,
            randomLoss:settings.loss ?? 0, burst:settings.burst ?? false,
            duplicate:settings.duplicate ?? 0, reorder:settings.reorder ?? 0};
    }
    return {up:direction(route.up ?? route), down:direction(route.down ?? route)};
}
