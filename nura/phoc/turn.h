#pragma once

#include <GLES2/gl2.h>
#include <stdbool.h>

/* Draws one step of turning from the old picture to the new one into the current framebuffer, which must hold the finished new picture:
 * both lie on one sheet that turns and changes its shape from the old screen to the new one, and blend into each other on the way.
 * tex: the old picture, width x height as the panel sees it; quarters: 1 = 90 degrees counterclockwise, 2 = 180, 3 = 90 clockwise;
 * progress: 0 = exactly the old picture, 1 = exactly the new one; fresh: first step of this turn.
 * Returns false if the graphics driver can't do it; then nothing has been drawn. */
bool turn_draw (GLuint tex, int width, int height, int quarters, float progress, bool fresh);
/* Gets the programs ready ahead of the first turn */
bool turn_prepare (int width, int height);
