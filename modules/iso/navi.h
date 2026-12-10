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
typedef struct NaviLink { float x0, y0, z0, x1, y1, z1, cost; } NaviLink;  /* cost: added to the way along it */
typedef struct NaviBox { float x, y, z, sx, sy, sz; int blocks, ladder; } NaviBox;   /* blocks: 0 walkable, 1 blocker */

NaviMap* navi_build(const NaviBox* boxes, int n);       /* NULL = out of memory (or no boxes) */
void navi_free(NaviMap* m);
void navi_area(const NaviMap* m, int* x0, int* y0, int* w, int* h);   /* the cells it covers */
int navi_levels(const NaviMap* m);
int navi_height(const NaviMap* m, int x, int y, int level);           /* the top there, NAVI_NONE = nothing */
int navi_stand(const NaviMap* m, int x, int y, int level, int agent); /* a character of agent x agent fits there */
/* what a tile is for walking, from its FT name ("<Set>_<Type>_...", a path before it is skipped): 0 walked on (floors,
 * stairs, steps, roofs, caps, wall tops), 1 blocks (objects, stones), -1 left out (invisible, special: as FreeFT);
 * *ladder = 1 for a segment of a ladder ("/Ladders/" in the path or "Ladder" in the name; it also blocks) */
int navi_kind(const char* name, int* ladder);

/* The graph for one character size (FreeFT's NaviMap::extractQuads): the cells where it stands are glued into
 * rectangles of one height (at most NAVI_QUAD on a side); two rectangles are joined when cells of them touch side by
 * side and differ by at most 1 in height. Links join two places that are not next to each other (ladders): each end
 * goes to the rectangle within 2 + agent cells of it whose height is nearest (at most 2 away). Regions: rectangles
 * that can reach each other get the same number (a goal in another region cannot be reached). */
#define NAVI_QUAD 24
typedef struct NaviGraph NaviGraph;
typedef struct NaviQuad { int x, y, w, h, z, region; } NaviQuad;
typedef struct NaviEdge { int a, b, link; } NaviEdge;                       /* link: its index, -1 side by side */

/* FT ladders: segments with one x, y and size are one ladder from the lowest bottom to the highest top (at least 3
 * high); one wider along X stands against a wall on its +Y side: climbed from -Y onto what is behind it at its top
 * (wider along Y: the same along X) - 154 of 162 ladders of the FT maps have a floor there. Writes at most cap links,
 * returns how many there are. */
int navi_ladders(const NaviBox* boxes, int n, NaviLink* out, int cap);
NaviGraph* navi_graph(const NaviMap* m, int agent, const NaviLink* links, int nlinks);
void navi_graph_free(NaviGraph* g);
int navi_quads(const NaviGraph* g);
const NaviQuad* navi_quad(const NaviGraph* g, int i);
int navi_edges(const NaviGraph* g);
const NaviEdge* navi_edge(const NaviGraph* g, int i);
int navi_link_ok(const NaviGraph* g, int link);                         /* both ends found a rectangle */
int navi_quad_at(const NaviGraph* g, int x, int y, int z);              /* the rectangle with (x, y) nearest z, -1 */
/* the rectangle near (x, y) (within r cells; the rectangles hold a character's corner cell) whose height is nearest z,
 * at most 2 away; -1 none */
int navi_quad_near(const NaviGraph* g, float x, float y, float z, int r);
/* the way from (sx, sy, sz) to (tx, ty, tz): A* over the rectangles (through each one at the point nearest the way so
 * far, a ladder from end to end), then straightened (a point is left out when the straight line past it stays on
 * rectangles; ladder ends stay). Returns the number of points (0 = no way: another region, or nothing to stand on
 * near the start or the goal); the points: navi_point(g, i) = x, y, z, the first one at the start. */
int navi_find(NaviGraph* g, float sx, float sy, float sz, float tx, float ty, float tz);
int navi_points(const NaviGraph* g);
const float* navi_point(const NaviGraph* g, int i);

#endif
