/* =============================================================================
 * game/monster_draw.c: each kind of monster, the monsters' shots, the exits
 *
 * SKELETON: every kind is drawn as the zombie until its own shape is made.
 * ============================================================================= */
#include "game/actor_parts.h"

void monster_draw(Depth3 *d, const Monster *m, float alpha)
{
    zombie_draw(d, m, alpha);
}

void projectiles_draw(Depth3 *d, const World *w, float alpha)
{
    (void)d; (void)w; (void)alpha;
}

void exits_draw(Depth3 *d, const World *w, float alpha)
{
    (void)d; (void)w; (void)alpha;
}
