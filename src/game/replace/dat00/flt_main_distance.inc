/* --- Draw distance (docs/draw-distance.md; a part of flt_main.c)

   With distance=far or farther (docs/settings.md) and vertices=native, the
   scene is drawn 2 or 4 times as far out as the console draws it. What the
   console's distances are, and what holds them:

   - the ground's cells and the map's objects are drawn to a squared
     distance of 0x120F7800 of the camera in their two-unit steps: 34814
     units, 17 cells (map_draw_rows, map_draw_rows_high, map_draw_objs);
     the missiles, the actors, the sprites, the gun's rounds and the debris
     to the same number in units, 17407, half as far (obj_draw_all);
   - the cells looked at are those of the view's outline on the ground
     (map_find_rows), five points whose far ones are at a squared 0x13237401
     two-unit steps (35840 units), marked in a grid of 23 rows of 32 bits;
   - a cell's or a thing's offset from the camera goes through the GTE as
     16-bit numbers (two-unit steps, so 65534 units), a depth is 16 bits
     (65535 units) and a pixel 11;
   - the order table has 0x880 entries of 16 units: 34816 units;
   - the fog begins at a depth of 0x7800 units (30720) and ends at 0x8800,
     with the table (flt_main_ground.inc).

   None of these is in the logic: the game's own tests of what the player
   or an enemy sees and locks are by distances of their own (the radar's,
   the missiles', tgt.c's), and what obj_draw_all leaves out still flies.

   Here the outline, the grid and the GTE are passed by, as the meshes
   pass the GTE by: the cells about the camera within the scale's distance
   are tried one by one, each by a sphere about it against the view's four
   sides and then, as the console's, by its vertices (ground_cell); the
   map's objects the same way; the actors and missiles the game left out
   for their distance are drawn after its own, from their far models. The
   fog's start and end, the largest depth and the order table grow by the
   scale (flt_main.c's distance_*, ground_fog_*).

   Within the console's distances a cell, an object or a model is given as
   without the setting, a packet a face at the game's entry. Past them a
   cell is one mesh (ground_cell_begin). */

/* The radius of the sphere a cell is tried by, in units: half its
   diagonal (a cell is 2048 across) and the ground's heights (the game's
   outline takes the ground to reach 3000 up, map_find_rows). */
#define DISTANCE_CELL_RADIUS 3600.0
/* A map object's: the largest model's reach about its place. */
#define DISTANCE_OBJECT_RADIUS 4096.0

/* Whether a sphere of radius r about p (the camera's space, in units) is
   wholly past one side of the view, by the sides' planes through the
   camera (ground_sides). */
static int distance_outside(const double p[3], double r)
{
    const double left = (double)DISP_CLIP_LEFT - GROUND_MID_X, right = (double)DISP_CLIP_RIGHT - GROUND_MID_X;
    const double top = (double)DISP_CLIP_TOP - GROUND_MID_Y, bottom = (double)DISP_CLIP_BOTTOM - GROUND_MID_Y;
    const double h = GROUND_SCREEN;

    if (p[2] < -r)
        return 1;
    if (h * p[0] - left * p[2] < -r * sqrt(h * h + left * left))
        return 1;
    if (right * p[2] - h * p[0] < -r * sqrt(h * h + right * right))
        return 1;
    if (h * p[1] - top * p[2] < -r * sqrt(h * h + top * top))
        return 1;
    if (bottom * p[2] - h * p[1] < -r * sqrt(h * h + bottom * bottom))
        return 1;
    return 0;
}

/* p, in two-unit steps about the camera, turned by the game's matrix into
   the camera's space, in units, and into the camera's rotation in floating
   point (camera_fix). */
static void distance_turned(const Scratch3F24 *w, const double p[3], double out[3])
{
    const MATRIX *r = &w->s.map.cell_m;
    int j;

    for (j = 0; j < 3; j++)
        out[j] = 2.0 * (r->m[j][0] * p[0] + r->m[j][1] * p[1] + r->m[j][2] * p[2]) / 4096.0;
    camera_fix(out, 1.0);
}

/* The ground's cells within the scale's distance, in place of the game's
   loops over its outline's rows (map_draw_rows; high: map_draw_rows_high):
   h the camera's height over the plane, in two-unit steps. The cells are
   tried in the game's order, row by row. */
static void distance_cells(Scratch3F24 *w, int h, int high)
{
    /* the cell under the camera, by the loops' own numbers: column i is
       (cx - (0x80 - i) * 4096 + 0x800) / 4 two-unit steps from it, row y
       (cz - (y - 0x81) * 4096 - 0x800) / 4 */
    const int i0 = 0x80 - ((w->cx + 0x800) >> 12), y0 = 0x81 + ((w->cz - 0x800) >> 12);
    const int reach = (17408 * distance_scale()) / 1024 + 2;
    const int flat = !high && (flt_mission_flags & 0x400);
    int i, y;

    for (y = y0 - reach; y <= y0 + reach; y++)
    {
        const int t = w->cz - (y - 0x81) * 4096 - 0x800;
        const int dz = high ? (t >> 2) - (t >> 8) : t >> 2;
        int row;

        if (high)
            row = (y + map_scroll_z / 4096) & 7;
        else if (y < 0)
            row = y & 7;
        else if (y >= 0x100)
            row = (y & 7) + 0xF8;
        else
            row = y;
        for (i = i0 - reach; i <= i0 + reach; i++)
        {
            const int x = (w->cx - (0x80 - i) * 4096 + 0x800) >> 2;
            const double squared = (double)x * x + (double)h * h + (double)dz * dz;
            const int past = squared > (double)DISTANCE_SQUARED;
            const MapModel *m;
            double p[3], c[3];
            int col;

            if (distance_past(squared))
                continue;
            /* the cell's middle on the plane, bent as its vertices are
               (ground_vertices) */
            p[0] = x;
            p[1] = h;
            p[2] = dz;
            if (high)
            {
                p[2] = (double)t / 4.0;
                p[2] -= p[2] / 64.0;
                p[1] += sqrt((double)x * x + (double)h * h + p[2] * p[2]) / 128.0;
                p[0] -= p[0] / 128.0;
            }
            else if (!flat)
            {
                double b[3];

                cell_curve(p, b);
                p[0] = b[0];
                p[1] = b[1];
                p[2] = b[2];
            }
            distance_turned(w, p, c);
            if (distance_outside(c, DISTANCE_CELL_RADIUS))
                continue;
            w->view.c.dx = x;
            w->view.c.dz = dz;
            w->view.c.row = row;
            /* the distance as the game's whole square root has it, where
               the game has one */
            w->dist = past ? (int)sqrt(squared) : SquareRoot0((int)squared);
            if (high)
            {
                col = (i - map_scroll_x / 4096) & 7;
                w->view.c.col = col;
                m = (const MapModel *)map_high_models[map_high_cells[(row << 3) | col]];
                if (m->tag != 0x5907)
                {
                    dbg_error++;
                    continue;
                }
                if (m->nvert >= 0x20)
                {
                    dbg_error |= 0x10;
                    continue;
                }
                PsyX_Trace_Object(ALPHAVILLE_TRACE_GROUND, ((y + map_scroll_z / 4096) & 0xFF) << 8 |
                                                               ((i - map_scroll_x / 4096) & 0xFF));
            }
            else
            {
                int s;

                if (i < 0)
                    col = i & 7;
                else if (i >= 0x100)
                    col = (i & 7) + 0xF8;
                else
                    col = i;
                w->view.c.col = col;
                PsyX_Trace_Object(ALPHAVILLE_TRACE_GROUND, row << 8 | col);
                s = map_cells[(row << 8) | col];
                if (s == 0)
                    continue;
                m = (const MapModel *)map_models[s];
                if (m->tag != 0x5907)
                {
                    dbg_error++;
                    continue;
                }
                if (m->nvert > 0x40)
                {
                    dbg_error |= 1;
                    continue;
                }
            }
            alphaville_distance_reached++;
            if (!past)
            {
                ground_cell(w, m, i, y);
                continue;
            }
            if (!ground_cell_begin())
                continue;
            ground_cell(w, m, i, y);
            ground_cell_end(w);
            alphaville_distance_cells++;
            if (high)
                alphaville_distance_high++;
        }
    }
}

/* The map's objects within the scale's distance, in place of the game's
   loop over those in its outline's box (map_draw_objs): pos the camera's
   place. */
static void distance_objects(const int *pos, Scratch3F24 *w)
{
    int i;

    for (i = 0; i < map_obj_count; i++)
    {
        const MapObj *r = map_objs + i;
        /* the game's whole two-unit steps, and the place without them */
        const int x = diff_of(r->x, pos[0]) >> 13, y = diff_of(r->y, pos[1]) >> 13, z = diff_of(r->z, pos[2]) >> 13;
        const double squared = (double)x * x + (double)y * y + (double)z * z;
        const int past = squared > (double)DISTANCE_SQUARED || abs(x) + abs(y) + abs(z) > 0xAFFF;
        const MapModel *m;
        double p[3], c[3];

        if ((r->flags & 0x500) != 0x500)
            continue;
        if (distance_past(squared))
            continue;
        p[0] = x - x / 128.0;
        p[1] = y;
        if (r->flags & 0x1000000)
            p[1] += sqrt(squared) / 128.0;
        p[2] = z - z / 128.0;
        distance_turned(w, p, c);
        if (distance_outside(c, DISTANCE_OBJECT_RADIUS))
            continue;
        w->dist = past ? (int)sqrt(squared) : SquareRoot0((int)squared);
        /* the rotation the object's vertices are turned by
           (ground_object_vertices): the camera's, times its own */
        gte_SetRotMatrix(&w->s.map.cell_m);
        PsyX_Trace_Object(ALPHAVILLE_TRACE_BUILDINGS, i);
        if (r->flags & 0x10000000)
        {
            w->sv[0] = r->rot_x;
            w->sv[1] = r->rot_y;
            w->sv[2] = r->rot_z;
            RotMatrixYXZ((SVECTOR *)w->sv, &w->s.map.zero_m);
            MulMatrix0(&w->s.map.cell_m, &w->s.map.zero_m, (MATRIX *)w->s.map.sub);
            SetRotMatrix((MATRIX *)w->s.map.sub);
        }
        m = (const MapModel *)map_models[r->model];
        if (m->tag != 0x5907)
        {
            dbg_error++;
            continue;
        }
        if (m->nvert >= 0x20)
        {
            dbg_error |= 1;
            continue;
        }
        if (!past)
        {
            ground_object(w, m, r, pos);
            continue;
        }
        if (!ground_cell_begin())
            continue;
        ground_object(w, m, r, pos);
        ground_cell_end(w);
        alphaville_distance_objects++;
    }
}

/* The missiles and the actors obj_draw_all left out for their distance and
   that are within the scale's, drawn as it draws its far ones: the far
   model (mdl_draw_ft's kind), the offset bent by the earth's curve for an
   actor with flag 0x1000000, turned by the camera's rotation and the
   thing's own. Called after the game's obj_draw_all. */
static void distance_models(void)
{
    Scratch3F24 *w = FLT_SCRATCH;
    const int *cam = &cam_obj.m.pos.vx;
    const int first = cam_mode == 1 || (cam_mode == 2 && cam_target == 0) ? 1 : 0;
    const MATRIX *v;
    int i, j;

    if (distance_scale() == 1 || !models_native())
        return;
    TransposeMatrix((MATRIX *)&cam_obj.mat, (MATRIX *)w->view.m);
    v = (const MATRIX *)w->view.m;
    for (i = 0; i < 0x10 + 0x40; i++)
    {
        const VECTOR *pos;
        const Angles *rot;
        const unsigned char *model;
        double p[3], place[3], squared;
        MATRIX own;
        SVECTOR sv;
        int x, y, z, curve = 0;

        if (i < 0x10)
        {
            const Missile *b = &wpn_missiles[i];

            if (!(b->flags & 0x100))
                continue;
            pos = &b->pos;
            rot = &b->rot;
            model = wpn_missile_model_far;
        }
        else
        {
            const Actor *o = obj_table[i - 0x10];

            if (i - 0x10 < first || (o->flags & 0x500) != 0x500)
                continue;
            pos = &o->m.pos;
            rot = &o->m.rot;
            model = obj_model_lods[o->lod_slot].lod_far;
            curve = (o->flags & 0x1000000) != 0;
        }
        x = diff_of(pos->vx, cam[0]) >> 12;
        y = diff_of(pos->vy, cam[1]) >> 12;
        z = diff_of(pos->vz, cam[2]) >> 12;
        squared = (double)x * x + (double)y * y + (double)z * z;
        if (abs(x) + abs(y) + abs(z) <= 0xAFFF && squared <= (double)DISTANCE_SQUARED)
            continue; /* the game drew it */
        if (distance_past(squared) || !model)
            continue;
        for (j = 0; j < 3; j++)
            p[j] = diff_of((&pos->vx)[j], cam[j]) / 4096.0;
        if (curve)
        {
            const double dist = sqrt(p[0] * p[0] + p[1] * p[1] + p[2] * p[2]);

            p[0] -= p[0] / 128.0;
            p[1] += dist / 128.0;
            p[2] -= p[2] / 128.0;
        }
        for (j = 0; j < 3; j++)
        {
            place[j] = (v->m[j][0] * p[0] + v->m[j][1] * p[1] + v->m[j][2] * p[2]) / 4096.0;
            w->view.m[5 + j] = (int)floor(place[j] + 0.5);
        }
        gte_SetRotMatrix(w->view.m);
        gte_SetTransMatrix(w->view.m);
        sv.vx = rot->pitch;
        sv.vy = rot->yaw;
        sv.vz = rot->roll;
        RotMatrixYXZ(&sv, &own);
        SetMulMatrix((MATRIX *)w->view.m, &own);
        PsyX_Trace_Object(ALPHAVILLE_TRACE_OBJECTS, trace_models++);
        model_draw(model, w, MODEL_FT, place, 0);
        alphaville_distance_models++;
    }
}
