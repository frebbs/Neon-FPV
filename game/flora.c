/* =============================================================================
 * game/flora.c: alien plants and props (see flora.h)
 *
 * SKELETON: places the props and their solids; the drawing comes later.
 * ============================================================================= */
#include "game/flora.h"

static void add_prop(Level *l, PropKind kind, Vec3 base, float size, Uint32 seed)
{
    if (l->prop_count >= LEVEL_MAX_PROPS) {
        l->dropped++;
        return;
    }
    LevelProp *p = &l->props[l->prop_count++];
    p->kind = kind;
    p->pos  = base;
    p->size = size;
    p->seed = seed;
}

void flora_tree(Level *l, Vec3 base, float height, Uint32 seed)
{
    add_prop(l, PROP_TREE, base, height, seed);
    (void)level_prism(l, base, height * 0.05f, height * 0.6f, 6, MAT_CLIP);
}

void flora_plant(Level *l, Vec3 base, float size, Uint32 seed)
{
    add_prop(l, PROP_PLANT, base, size, seed);
}

void flora_rock(Level *l, Vec3 base, float size, Uint32 seed)
{
    add_prop(l, PROP_ROCK, base, size, seed);
    (void)level_prism(l, base, size * 0.5f, size * 0.6f, 7, MAT_CLIP);
}
