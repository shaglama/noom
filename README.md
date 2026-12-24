# noom

A first-person shooter written in [Nitpick](https://github.com/alternative-intelligence-cp/nitpick), with strong inspiration from Doom and the other 2.5D shooters of the early 1990s.

noom is its own game, the way SuperTux is its own game beside Super Mario Bros.: you can see the inspiration, but the engine, the levels, the art and the sound are all new. It uses no code or assets from Doom or any other game.

## The idea

"Can it run Doom?" is how people ask whether a platform can really do real-time 3D, input and sound. noom answers that question for Nitpick in its own way, with a game built from the ground up in the language: the renderer, the game loop, the levels and the rules.

The plan is to write the same engine twice, once in Nitpick and once in C, and to build the C version with two compilers: [ncc](https://github.com/shaglama/ncc), a C compiler written in Nitpick, and a standard C compiler. That gives three builds of one game doing the same work, frame for frame, to compare for speed and behaviour. A fixed demo run also makes it a repeatable benchmark.

## Status

On the back burner: nothing is built yet. Plans will go in `roadmap/` and notes in `research/`. Like Nitpick itself, this is an experimental, personal project, and it comes with no promises.
