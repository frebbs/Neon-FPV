// game/shaders/shadow3d.frag: the sun's shadow pass (game/depth3d/depth3d_shadow.c)
// Depth only: the GPU writes each pixel's depth by itself, so there is no
// colour to work out. SDL_GPU still wants a fragment shader in every
// pipeline: this is it, doing nothing.
#version 450

void main()
{
}
