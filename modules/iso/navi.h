/* MiniSharpNX - module iso: where a character can stand (the idea of FreeFT's NaviHeightmap, src/navi_heightmap.cpp).
 *
 * Every map cell (1 x 1 of the floor) keeps up to NAVI_LEVELS heights at which one can stand: the tops of walkable
 * boxes (floors, stairs, roofs, tops of walls). Boxes are taken from the lowest bottom up: a box whose bottom is at most
 * NAVI_MERGE above a level's top lies on it (a floor on the ground, a kerb, a step) and becomes its new top; a higher
 * one starts a new level (a roof over a room). Blockers (objects: furniture, barrels) take away the levels whose top is
 * between their bottom - NAVI_MERGE and their top.
 * A character of size a x a stands at (x, y) when all a x a cells have a level there, each at most 1 higher or lower
 * than its neighbour (FreeFT's NaviHeightmap::test) - so a wall top 12 over the floor is not reached from the floor,
 * a stair of steps 1 high is. */
#ifndef MS_NAVI_H
#define MS_NAVI_H

#define NAVI_LEVELS 16
#define NAVI_MERGE 4
#define NAVI_NONE (-32768)

typedef struct NaviMap NaviMap;
typedef struct NaviBox { float x, y, z, sx, sy, sz; int blocks; } NaviBox;   /* blocks: 0 walkable, 1 blocker */

NaviMap* navi_build(const NaviBox* boxes, int n);       /* NULL = out of memory (or no boxes) */
void navi_free(NaviMap* m);
void navi_area(const NaviMap* m, int* x0, int* y0, int* w, int* h);   /* the cells it covers */
int navi_levels(const NaviMap* m);
int navi_height(const NaviMap* m, int x, int y, int level);           /* the top there, NAVI_NONE = nothing */
int navi_stand(const NaviMap* m, int x, int y, int level, int agent); /* a character of agent x agent fits there */

#endif
