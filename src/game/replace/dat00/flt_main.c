/* The player's aircraft behind it while the look turns the view
   (19078.c). Behind the aircraft (cam_mode 2, the camera on the player),
   obj_draw_all draws the aircraft in the camera's own space: at a fixed
   place before the camera, turned only by its controls' deflection, as
   the game's camera follows its attitude. The view turned, it would stay
   so on the screen, turning with the camera. Its parts and its exhaust
   (mdl_draw_lit, obj_draw_exhaust, drawn only there) are moved from the
   game's camera's space into the turned view's: the rotation and the
   translation they are drawn with are those of the game, then the turn.

   Seen so from where the game's camera never is (below it, ahead of it),
   the model has gaps: faces never seen behind it were not made, and the
   game draws only those facing the camera. The view turned, each face is
   drawn from its back too, lit as the side it shows, so that a gap shows
   the far side's inside rather than the sky. Those are drawn first where
   they fall in the same place as a face's front (the order table's
   entries draw the last linked first), so the front covers them.

   With model=replay (alphaville.cfg), the aircraft behind it is drawn
   instead, turned or not, as the replays draw it and as every other
   aircraft is: from its whole model (the one the enemies flying it use),
   in the world, as if the camera were the game's own (cam_mode 0) for
   the call. That model has faces all round, where the one behind it has
   moving controls and the sun's light. Its exhaust, drawn only with the
   model behind it, is drawn after as obj_draw_all draws it there.

   The gun's muzzle flash, which the game puts on the screen at the nose,
   is left out while the view is turned, behind the aircraft or in the
   cockpit.

   And the flight's frame, flt_frame: frames drawn between the game's, at
   the display's rate (at the end). */
REPLACES(flt_frame)
REPLACES(flt_draw)
REPLACES(obj_draw_all)
REPLACES(mdl_draw_lit)
REPLACES(mdl_draw_gt)
REPLACES(obj_draw_exhaust)

extern int alphaville_model_replay; /* src/settings.c: model=replay */

extern int alphaville_cam_turned;                         /* 19078.c */
extern CamObj alphaville_cam_view;                        /* 19078.c */

void alphaville_view_turn(MATRIX *turn); /* 19078.c */

/* The turn into the view's space, this frame, while the aircraft is drawn
   in the game's camera's space. */
static int view_ready;
static MATRIX view_turn;

/* The GTE's rotation and translation turned into the view's, the game's
   kept in *saved; 0 when the view is not turned. */
static int view_apply(MATRIX *saved)
{
    MATRIX turned;
    int i, j;

    if (!view_ready)
        return 0;
    gte_ReadRotMatrix(saved);
    for (i = 0; i < 3; i++)
    {
        for (j = 0; j < 3; j++)
            turned.m[i][j] = (short)((view_turn.m[i][0] * saved->m[0][j] +
                                      view_turn.m[i][1] * saved->m[1][j] +
                                      view_turn.m[i][2] * saved->m[2][j]) >> 12);
        turned.t[i] = ((view_turn.m[i][0] * saved->t[0] + view_turn.m[i][1] * saved->t[1] +
                        view_turn.m[i][2] * saved->t[2]) >> 12) + view_turn.t[i];
    }
    SetRotMatrix(&turned);
    SetTransMatrix(&turned);
    return 1;
}

static void view_restore(MATRIX *saved)
{
    SetRotMatrix(saved);
    SetTransMatrix(saved);
}

/* Behind the aircraft with the view turned, this frame: where the
   aircraft was drawn in the turned view (its parts' origin, the place the
   game gives it before its camera, turned), and where the world puts it
   in that view; for the camera log (src/game/develop/). */
int alphaville_aircraft_turned;
int alphaville_aircraft_drawn[3], alphaville_aircraft_at[3];
int alphaville_aircraft_backs; /* and how many faces' backs drawn */

/* Behind the aircraft with model=replay, this frame: whether its whole
   model was drawn (the camera log). */
static int whole_ready;
int alphaville_aircraft_whole;

static void aircraft_places(void)
{
    const MATRIX *v = &alphaville_cam_view.mat;
    const PS *ob = (const PS *)obj_table[0];
    int s[3], d[3];
    int i;

    s[0] = 0;
    s[1] = ob->part_ofs[0][1];
    s[2] = ob->part_ofs[0][2];
    d[0] = (ob->m.pos.vx - alphaville_cam_view.m.pos.vx) >> 10;
    d[1] = (ob->m.pos.vy - alphaville_cam_view.m.pos.vy) >> 10;
    d[2] = (ob->m.pos.vz - alphaville_cam_view.m.pos.vz) >> 10;
    for (i = 0; i < 3; i++)
    {
        alphaville_aircraft_drawn[i] = ((view_turn.m[i][0] * s[0] + view_turn.m[i][1] * s[1] +
                                         view_turn.m[i][2] * s[2]) >> 12) + view_turn.t[i];
        alphaville_aircraft_at[i] = (v->m[0][i] * d[0] + v->m[1][i] * d[1] + v->m[2][i] * d[2]) >> 12;
    }
}

/* The faces' backs, in packets of their own, a frame's for each display
   buffer as the game's (prim_gt3_buf). */
#define BACK_MAX 1024
static POLY_GT3 back_gt3[2][BACK_MAX];
static POLY_GT4 back_gt4[2][BACK_MAX];
static POLY_F4 back_f4[2][BACK_MAX];
static int back_n3, back_n4, back_nf;

/* The normals nv names (four bytes, a byte each), turned round. */
static void back_normals(const unsigned char *u, u32 nv, SVECTOR v[4])
{
    int k;

    for (k = 0; k < 4; k++)
    {
        const short *n = (const short *)(u + ((nv >> (k * 8)) & 0xFF) * 8);

        v[k].vx = (short)-n[0];
        v[k].vy = (short)-n[1];
        v[k].vz = (short)-n[2];
        v[k].pad = 0;
    }
}

/* The order table's entry for a face of the vertices i, as mdl_draw_lit's:
   by the farthest; 0 for none. Whether it faces away in *away. */
static int back_entry(Scratch3F24 *w, const int *i, int n, int *away)
{
    u32 m = 0;
    int k;

    gte_ldsxy3(w->s.mdl.sxy[i[0]], w->s.mdl.sxy[i[1]], w->s.mdl.sxy[i[2]]);
    gte_nclip();
    gte_stopz(&w->otz.z);
    *away = w->otz.z < 0;
    for (k = 0; k < n; k++)
        if (m < (u32)w->s.mdl.sz[i[k]])
            m = w->s.mdl.sz[i[k]];
    m >>= 6;
    return m < 0x880 ? (int)m : 0;
}

/* After mdl_draw_lit has drawn model a's faces that face the camera, with
   its vertices where it projected them: the backs of the others. */
static void back_faces(unsigned char *a, Scratch3F24 *w)
{
    MdlHeadLit *p = (MdlHeadLit *)a;
    const MdlFaceLT3 *t;
    const MdlFaceLT4 *q;
    unsigned char *u;
    SVECTOR nv[4];
    int i, k, m, away;
    int idx[4];
    int code;

    if (p->tag != 0x5940 || p->nvert >= 0x9F)
        return;
    t = (const MdlFaceLT3 *)(a + p->faces);
    u = a + p->normals;
    for (i = 0; i < p->ntri; i++, t++)
    {
        POLY_GT3 *prim;

        for (k = 0; k < 3; k++)
            idx[k] = (t->idx >> (k * 8)) & 0xFF;
        m = back_entry(w, idx, 3, &away);
        if (!away || !m || back_n3 >= BACK_MAX)
            continue;
        prim = &back_gt3[disp_buf][back_n3++];
        setPolyGT3(prim);
        code = 0x34808080;
        gte_ldrgb(&code);
        back_normals(u, (u32)t->nv, nv);
        gte_ldv3(&nv[0], &nv[1], &nv[2]);
        gte_nct();
        gte_strgb3(&prim->r0, &prim->r1, &prim->r2);
        *(int *)&prim->u0 = t->uv[0];
        *(int *)&prim->u1 = t->uv[1];
        *(int *)&prim->u2 = t->uv[2];
        *(int *)&prim->x0 = w->s.mdl.sxy[idx[0]];
        *(int *)&prim->x1 = w->s.mdl.sxy[idx[1]];
        *(int *)&prim->x2 = w->s.mdl.sxy[idx[2]];
        addPrim(w->ot + m, prim);
    }
    q = (const MdlFaceLT4 *)t;
    for (i = 0; i < p->nquad; i++, q++)
    {
        for (k = 0; k < 4; k++)
            idx[k] = (q->idx >> (k * 8)) & 0xFF;
        m = back_entry(w, idx, 4, &away);
        if (!away || !m)
            continue;
        if (q->uv[2] & 0x2000000)
        {
            POLY_GT4 *prim;

            if (back_n4 >= BACK_MAX)
                continue;
            prim = &back_gt4[disp_buf][back_n4++];
            setPolyGT4(prim);
            code = 0x3C808080;
            gte_ldrgb(&code);
            back_normals(u, (u32)q->nv, nv);
            gte_ldv3(&nv[0], &nv[1], &nv[2]);
            gte_nct();
            gte_strgb3(&prim->r0, &prim->r1, &prim->r2);
            gte_ldv0(&nv[3]);
            gte_ncs();
            gte_strgb(&prim->r3);
            *(int *)&prim->u0 = q->uv[0];
            *(int *)&prim->u1 = q->uv[1];
            *(int *)&prim->u2 = q->uv[2];
            *(int *)&prim->u3 = q->uv[3];
            *(int *)&prim->x0 = w->s.mdl.sxy[idx[0]];
            *(int *)&prim->x1 = w->s.mdl.sxy[idx[1]];
            *(int *)&prim->x2 = w->s.mdl.sxy[idx[2]];
            *(int *)&prim->x3 = w->s.mdl.sxy[idx[3]];
            addPrim(w->ot + m, prim);
        }
        else
        {
            POLY_F4 *prim;

            if (back_nf >= BACK_MAX)
                continue;
            prim = &back_f4[disp_buf][back_nf++];
            setPolyF4(prim);
            *(u_long *)&prim->r0 = q->nv;
            *(int *)&prim->x0 = w->s.mdl.sxy[idx[0]];
            *(int *)&prim->x1 = w->s.mdl.sxy[idx[1]];
            *(int *)&prim->x2 = w->s.mdl.sxy[idx[2]];
            *(int *)&prim->x3 = w->s.mdl.sxy[idx[3]];
            addPrim(w->ot + m, prim);
        }
    }
}

/* The exhaust, as obj_draw_all draws it with the model behind the
   aircraft: in the game's camera's space, turned by the controls'
   deflection, at the place the game gives the aircraft before it. */
static void aircraft_exhaust(void)
{
    PS *ob = (PS *)obj_table[0];
    Scratch3F24 *w = FLT_SCRATCH;
    SVECTOR sv;
    MATRIX m;

    if ((ob->flags & 0x700) != 0x700 || ob->engines == 0)
        return;
    MulMatrix0((MATRIX *)gte_light_matrix, &ob->mat, &m);
    SetLightMatrix(&m);
    sv.vx = ob->pitch_defl;
    sv.vy = ob->yaw_defl;
    sv.vz = ob->roll_defl;
    RotMatrix(&sv, &m);
    SetRotMatrix(&m);
    m.t[0] = 0;
    m.t[1] = ob->part_ofs[0][1];
    m.t[2] = ob->part_ofs[0][2];
    SetTransMatrix(&m);
    obj_draw_exhaust(ob, 0, w);
    if (ob->engines >= 2)
        obj_draw_exhaust(ob, 1, w);
}

void obj_draw_all(void)
{
    int flash = 0;

    alphaville_aircraft_turned = 0;
    alphaville_aircraft_whole = 0;
    whole_ready = alphaville_model_replay && cam_mode == 2 && cam_target == 0;
    if (!alphaville_cam_turned && !whole_ready)
    {
        BELLISSIMA(obj_draw_all)();
        return;
    }
    view_ready = alphaville_cam_turned && cam_mode == 2 && cam_target == 0;
    alphaville_aircraft_turned = view_ready;
    if (view_ready)
    {
        alphaville_view_turn(&view_turn);
        aircraft_places();
        back_n3 = back_n4 = back_nf = 0;
    }
    if (alphaville_cam_turned)
    {
        flash = plr_muzzle_flash->flags & 0x100;
        plr_muzzle_flash->flags &= ~0x100;
    }
    if (whole_ready)
    {
        cam_mode = 0;
        BELLISSIMA(obj_draw_all)();
        cam_mode = 2;
        aircraft_exhaust();
    }
    else
        BELLISSIMA(obj_draw_all)();
    alphaville_aircraft_backs = back_n3 + back_n4 + back_nf;
    plr_muzzle_flash->flags |= flash;
    view_ready = 0;
    whole_ready = 0;
}

/* Counts the player's whole model drawn, for the camera log. */
void mdl_draw_gt(unsigned char *a, Scratch3F24 *w)
{
    if (whole_ready && a == obj_model_lods[obj_table[0]->lod_slot].lod_near)
        alphaville_aircraft_whole = 1;
    BELLISSIMA(mdl_draw_gt)(a, w);
}

void mdl_draw_lit(unsigned char *a, Scratch3F24 *w)
{
    MATRIX saved;
    int turned = view_apply(&saved);

    BELLISSIMA(mdl_draw_lit)(a, w);
    if (turned)
    {
        back_faces(a, w);
        view_restore(&saved);
    }
}

void obj_draw_exhaust(PS *o, int k, Scratch3F24 *w)
{
    MATRIX saved;
    int turned = view_apply(&saved);

    BELLISSIMA(obj_draw_exhaust)(o, k, w);
    if (turned)
        view_restore(&saved);
}

/* --- The flight at the display's rate (docs/refresh-rate.md) ------------

   flt_frame is the game's frame: it updates the world (unless paused),
   draws it and shows it, 30 times a second. With framerate=display the
   port then draws more frames before the next update, as many as the
   display shows until it is due (src/game/frame.c,
   alphaville_frame_between); a development build's --draws N draws N - 1,
   by count, and so does framerate=display under virtual time (--fast), 1.

   A frame between is the game's frame with its update left out, as when
   paused (sys_paused, which the HUD's counters and blinking heed too), but
   without the pause's menu; with no button new (pad_pressed, which pauses;
   pad_raw_repeat, which moves the pause menu's cursor); the camera where
   the update left it (19078.c, cam_follow); and the BIOS's random numbers,
   which the radar's jamming noise draws from, put back after. The game
   then goes on from what its update left, as with one frame for each (the
   hfr test, docs/testing.md).

   Each frame, the update's and those between, is drawn with the camera
   and the player placed between their last two poses, by the time since
   the update (share, of 4096): the update's own frame shows the pose
   before, the frames after it go on towards the newest, which the next
   update's frame then shows. The picture is so one update behind the
   game, and never shows a place the game did not reach. flt_draw keeps
   the poses as the update leaves them (the camera's once cam_follow has
   run, which it calls itself first), places them for the drawing, and
   puts the newest back after it, so that the game goes on from exactly
   what it left. A pose is placed between only when the two are of the
   same view: the camera's mode and its target the same, not much further
   apart than an aircraft flies in an update, and turned by less than a
   quarter turn; otherwise, as at a cut (the look back), the newest is
   drawn. With framerate=console, the newest always. */

int alphaville_drawing_between;
unsigned int alphaville_flight_updates, alphaville_flight_frames;
/* The most frames between two updates: 16 in all at 480 Hz. */
#define BETWEEN_MAX 15
/* How many updates were drawn in 1 frame, 2, ... (a development build
   prints it when it quits). */
unsigned int alphaville_flight_spread[BETWEEN_MAX + 1];
/* The share of the frame being drawn (a development build logs it). */
int alphaville_drawn_share = 4096;

extern int alphaville_framerate_display; /* src/settings.c */
extern int PsyX_IsVirtualTime(void);

#ifdef ALPHAVILLE_DEVELOPMENT
/* The development build's part (src/game/develop/dat00/flt_main.c). */
static void develop_frame_update(void);
static void develop_frame_logged(void);
static void develop_draw_begin(void);
static void develop_draw_end(void);
extern int alphaville_develop_draws;
#endif

/* --- Poses */

#include <math.h>
#include <stddef.h>

/* What the drawing reads of the camera and of the player's record from
   its motion on: position and angles, then the matrices built from them.
   The player's record is laid out as the camera from there. */
typedef CamObj Pose;
_Static_assert(offsetof(PS, path_mat) - offsetof(PS, m) == offsetof(CamObj, path_mat),
               "the player's record from its motion laid out as the camera");

#define POSE_PLAYER() ((Pose *)&plr_actor->m)

/* Further apart than this between two updates (a coordinate), a pose is a
   cut: some 30 times what an aircraft flies in one (0x22000 at its cruise
   in mission 1). */
#define POSE_CUT 0x400000

typedef struct
{
    Pose camera, game, player; /* the view, the game's camera, the player */
    int mode, target;          /* cam_mode, cam_target */
} Poses;

static Poses poses_last, poses_before;
static int poses_kept;   /* the updates kept, up to 2 */
static int share_next = 4096; /* where flt_frame wants the next frame drawn */

/* The game's camera while the look turns the view (19078.c), else the
   camera itself. */
extern int alphaville_cam_turned;
extern CamObj alphaville_cam_game;
extern int alphaville_camera_held; /* 19078.c: cam_follow leaves the camera */

static void poses_keep(void)
{
    poses_before = poses_last;
    poses_last.camera = cam_obj;
    poses_last.game = alphaville_cam_turned ? alphaville_cam_game : cam_obj;
    poses_last.player = *POSE_PLAYER();
    poses_last.mode = cam_mode;
    poses_last.target = cam_target;
    if (poses_kept < 2)
        poses_kept++;
}

typedef struct
{
    float w, x, y, z;
} Quat;

static Quat quat_from(const float m[3][3])
{
    Quat q;
    float t = m[0][0] + m[1][1] + m[2][2];

    if (t > 0)
    {
        float s = sqrtf(t + 1) * 2;
        q.w = s / 4;
        q.x = (m[2][1] - m[1][2]) / s;
        q.y = (m[0][2] - m[2][0]) / s;
        q.z = (m[1][0] - m[0][1]) / s;
    }
    else if (m[0][0] > m[1][1] && m[0][0] > m[2][2])
    {
        float s = sqrtf(1 + m[0][0] - m[1][1] - m[2][2]) * 2;
        q.w = (m[2][1] - m[1][2]) / s;
        q.x = s / 4;
        q.y = (m[0][1] + m[1][0]) / s;
        q.z = (m[0][2] + m[2][0]) / s;
    }
    else if (m[1][1] > m[2][2])
    {
        float s = sqrtf(1 + m[1][1] - m[0][0] - m[2][2]) * 2;
        q.w = (m[0][2] - m[2][0]) / s;
        q.x = (m[0][1] + m[1][0]) / s;
        q.y = s / 4;
        q.z = (m[1][2] + m[2][1]) / s;
    }
    else
    {
        float s = sqrtf(1 + m[2][2] - m[0][0] - m[1][1]) * 2;
        q.w = (m[1][0] - m[0][1]) / s;
        q.x = (m[0][2] + m[2][0]) / s;
        q.y = (m[1][2] + m[2][1]) / s;
        q.z = s / 4;
    }
    return q;
}

static void quat_to(Quat q, float m[3][3])
{
    float n = q.w * q.w + q.x * q.x + q.y * q.y + q.z * q.z;
    float s = n > 0 ? 2 / n : 0;

    m[0][0] = 1 - s * (q.y * q.y + q.z * q.z);
    m[0][1] = s * (q.x * q.y - q.w * q.z);
    m[0][2] = s * (q.x * q.z + q.w * q.y);
    m[1][0] = s * (q.x * q.y + q.w * q.z);
    m[1][1] = 1 - s * (q.x * q.x + q.z * q.z);
    m[1][2] = s * (q.y * q.z - q.w * q.x);
    m[2][0] = s * (q.x * q.z - q.w * q.y);
    m[2][1] = s * (q.y * q.z + q.w * q.x);
    m[2][2] = 1 - s * (q.x * q.x + q.y * q.y);
}

/* The rotation share of the way from a to b, the short way (normalized
   linear interpolation of their quaternions, close enough to a slerp over
   a 30th of a second's turn); the translations in a straight line. Into
   *out and, at four times its scale (the game's int matrices), *wide. */
static void turn_between(const MATRIX *a, const MATRIX *b, int share, MATRIX *out, S36 *wide)
{
    float ma[3][3], mb[3][3], m[3][3], u = share / 4096.0f;
    Quat qa, qb, q;
    int i, j;

    for (i = 0; i < 3; i++)
    {
        for (j = 0; j < 3; j++)
        {
            ma[i][j] = a->m[i][j] / 4096.0f;
            mb[i][j] = b->m[i][j] / 4096.0f;
        }
    }
    qa = quat_from(ma);
    qb = quat_from(mb);
    if (qa.w * qb.w + qa.x * qb.x + qa.y * qb.y + qa.z * qb.z < 0)
    {
        qb.w = -qb.w;
        qb.x = -qb.x;
        qb.y = -qb.y;
        qb.z = -qb.z;
    }
    q.w = qa.w + (qb.w - qa.w) * u;
    q.x = qa.x + (qb.x - qa.x) * u;
    q.y = qa.y + (qb.y - qa.y) * u;
    q.z = qa.z + (qb.z - qa.z) * u;
    quat_to(q, m);
    for (i = 0; i < 3; i++)
    {
        for (j = 0; j < 3; j++)
        {
            out->m[i][j] = (short)lrintf(m[i][j] * 4096);
            if (wide)
                wide->f[i * 3 + j] = (int)lrintf(m[i][j] * 16384);
        }
        out->t[i] = a->t[i] + (int)(((long long)(b->t[i] - a->t[i]) * share) >> 12);
    }
}

static int int_between(int a, int b, int share)
{
    return a + (int)(((long long)b - a) * share >> 12);
}

/* An angle (4096 a turn) the short way round. */
static int angle_between(int a, int b, int share)
{
    int d = b - a;

    d = ((d + 2048) & 4095) - 2048;
    return a + d * share / 4096;
}

static void angles_between(const Angles *a, const Angles *b, int share, Angles *out)
{
    out->pitch = angle_between(a->pitch, b->pitch, share);
    out->yaw = angle_between(a->yaw, b->yaw, share);
    out->roll = angle_between(a->roll, b->roll, share);
}

/* Whether two poses are of the same thing, close enough to draw between:
   not further apart than POSE_CUT, and turned by less than a quarter turn
   (the trace of one's matrix times the other's transpose, 1 + 2 cos of the
   angle between, above 1): the look back is a cut. */
static int pose_near(const Pose *a, const Pose *b)
{
    long long trace = 0;
    int i, j;

    for (i = 0; i < 3; i++)
    {
        for (j = 0; j < 3; j++)
            trace += (long long)a->mat.m[i][j] * b->mat.m[i][j];
    }
    return abs(b->m.pos.vx - a->m.pos.vx) < POSE_CUT && abs(b->m.pos.vy - a->m.pos.vy) < POSE_CUT &&
           abs(b->m.pos.vz - a->m.pos.vz) < POSE_CUT && trace > 4096LL * 4096;
}

/* Into *out (the newest pose, as the game left it), its place share of the
   way from a to b. */
static void pose_between(const Pose *a, const Pose *b, int share, Pose *out)
{
    out->m.pos.vx = int_between(a->m.pos.vx, b->m.pos.vx, share);
    out->m.pos.vy = int_between(a->m.pos.vy, b->m.pos.vy, share);
    out->m.pos.vz = int_between(a->m.pos.vz, b->m.pos.vz, share);
    angles_between(&a->m.rot, &b->m.rot, share, &out->m.rot);
    angles_between(&a->m.path, &b->m.path, share, &out->m.path);
    turn_between(&a->mat, &b->mat, share, &out->mat, &out->imat);
    turn_between(&a->path_mat, &b->path_mat, share, &out->path_mat, &out->path_imat);
}

/* The camera and the player placed for the frame (0 when the newest are
   drawn as they are). */
static int poses_place(int share)
{
    const Poses *a = &poses_before, *b = &poses_last;

    if (share >= 4096 || poses_kept < 2)
        return 0;
    if (a->mode == b->mode && a->target == b->target && pose_near(&a->camera, &b->camera))
    {
        pose_between(&a->camera, &b->camera, share, &cam_obj);
        if (alphaville_cam_turned)
        {
            pose_between(&a->game, &b->game, share, &alphaville_cam_game);
            alphaville_cam_view = cam_obj;
        }
    }
    if (pose_near(&a->player, &b->player))
        pose_between(&a->player, &b->player, share, POSE_PLAYER());
    return 1;
}

/* The newest poses back, as the game left them; and the player's shadow
   where flt_draw puts it from them. */
static void poses_restore(void)
{
    int *p = (int *)plr_actor;
    int *s = plr_shadow;

    cam_obj = poses_last.camera;
    if (alphaville_cam_turned)
    {
        alphaville_cam_game = poses_last.game;
        alphaville_cam_view = cam_obj;
    }
    *POSE_PLAYER() = poses_last.player;
    if (p[0] & 0x400)
    {
        s[1] = p[9];
        s[3] = p[11];
    }
}

/* The flight's drawing: the camera moved by the game (cam_follow, which
   flt_draw calls first) for its updates' frames, the poses kept, then
   placed for this frame. */
void flt_draw(int a)
{
    int placed;

#ifdef ALPHAVILLE_DEVELOPMENT
    develop_draw_begin();
#endif
    if (!alphaville_drawing_between)
    {
        if (cam_mode)
            cam_follow();
        poses_keep();
    }
    alphaville_drawn_share = share_next;
    placed = poses_place(share_next);
    /* cam_follow has run: flt_draw's own call leaves the camera so. */
    alphaville_camera_held = 1;
    BELLISSIMA(flt_draw)(a);
    alphaville_camera_held = 0;
#ifdef ALPHAVILLE_DEVELOPMENT
    develop_draw_end();
#endif
    if (placed)
        poses_restore();
}

/* --- Frames */

static void draw_between(int share)
{
    int paused = sys_paused;
    int pressed = pad_pressed;
    int repeat = pad_raw_repeat;
    unsigned int seed = psx_rand_seed();

    alphaville_drawing_between = 1;
    share_next = share;
    if (paused == 0)
        sys_paused = 2;
    pad_pressed = 0;
    pad_raw_repeat = 0;
    BELLISSIMA(flt_frame)();
    sys_paused = paused;
    pad_pressed = pressed;
    pad_raw_repeat = repeat;
    psx_srand(seed);
    alphaville_drawing_between = 0;
    alphaville_flight_frames++;
}

void flt_frame(void)
{
    int counted = 0; /* the frames for each update, by count; 0 by the clock */
    int i = 1, share;

#ifdef ALPHAVILLE_DEVELOPMENT
    develop_frame_update();
    counted = alphaville_develop_draws;
#endif
    if (!counted && alphaville_framerate_display && PsyX_IsVirtualTime())
        counted = 2;
    alphaville_frame_paced(alphaville_framerate_display && !counted);
    /* The update's frame shows the pose before it, when frames between
       follow. */
    share_next = counted > 1 || (!counted && alphaville_framerate_display) ? 0 : 4096;
    BELLISSIMA(flt_frame)();
    alphaville_flight_updates++;
    alphaville_flight_frames++;
#ifdef ALPHAVILLE_DEVELOPMENT
    develop_frame_logged();
#endif
    if (counted)
    {
        alphaville_frame_unwaited(1);
        for (; i < counted; i++)
            draw_between(i * 4096 / counted);
        alphaville_frame_unwaited(0);
    }
    else if (alphaville_framerate_display)
    {
        for (; i <= BETWEEN_MAX && alphaville_frame_between(i == 1, &share); i++)
            draw_between(share);
    }
    alphaville_flight_spread[i - 1]++;
    alphaville_frame_paced(0);
}
