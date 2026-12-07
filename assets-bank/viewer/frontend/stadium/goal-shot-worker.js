import {createGoalNet} from './goal-net-model.js';

// Solve each rehearsal once off the UI thread. Both cages play the same samples.
self.onmessage=({data:{opening,mode,power,arrival}})=>{
  const shot=createGoalNet(opening).simulate(mode,power,arrival);
  self.postMessage({mode,shot},shot.samples.map(frame=>frame.points.buffer));
};
