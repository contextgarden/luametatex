/*
    See license.txt in the root of this project.
*/

# include <luametatex.h>
# include "utilities/auxbytemaps.h"
# include "lmtbytemaplib.h"

/*tex 

The code was prototyped in \LUA\ with Gemini: formulating a demand, showing a rough setup, pointing
to template code, setting boundary conditions and from there a at first sight simple solution 
evolved so the code became a bit more complex than originally intended. We also had to bring 
runtime down to reasonable and find solutions for (persistent) mis-predictions (a rather visual 
issue but Gemini could be fed with logs and was able to identify potential problems and come up
with solutions. A nice example of \LLM\ assisted editing. 

What was interesting is that at some point in the \quote {discussion} Gemini reflected on some 
artifacts by mentioning that the \quote {a} was a Computer Modern one and when asked how it knew, 
it explained that the serif was typical for CM and that the metrics were also familiar and 
distinctive. We use the outline specifications that \CONTEXT\ extracts from fonts for use in 
e.g.\ \METAPOST, and the conclusions were based on that and the bitmap. At that moment it hadn't 
yet seen that we were in the \CONTEXT|/|\LUAMETATEX\ universe (it normally is quick in figuring 
that out).

The original idea was optical kerning but in the end we focus on logos and (large) display text 
instead. The bitmap rendering was on the agenda for along time and also serves different purposes. 
It is actually the smallest part of the code. 

This is sort of experimental and I might change keys and defaults depending on current experiment 
with documents and fonts and such. Also, these are basically helpers that are now targeted at 
users out exclusively used for \CONTEXT\ specific purposes. Some methods have many options which 
is just a side effect of trying out variants. I admit that although it was clear when reasoning 
towards something we could use I also lost a bit track of the past (due to these free and thereby
non-persistent sessions).

Here is a Gemini summary asked for: The code draws on classic computer-vision, rasterization, 
and computational|-|typography techniques rather than one single paper. Here is where the core 
ideas come from and how they map to the C code and \LUA\ pipeline. 

\startitemize

\startitem Chamfer Distance Transform (3/4 Weights)

    \startitemize
        \startitem
            Origins: Chamfer distance transforms were introduced by Barrow et al.
            (1977) for template matching and later refined with integer local
            mask weights—most notably Borgefors (1984, 1986)—to approximate
            Euclidean distance quickly on a discrete grid using two linear passes
            (top-down|/|left-right, then bottom-up|/|right-left).
        \stopitem
        \startitem
            The 3 and 4 weights: On a square pixel grid, orthogonal neighbors sit
            at distance \im {1} and diagonal neighbors sit at \im {\sqrt {2}
            \approx 1.4142}. Multiplying by \im {3} gives \im {3} for orthogonal
            steps and \im {4.24} for diagonal steps; rounding the diagonal weight
            to \im {4} lets the entire propagation run in integer arithmetic with
            scale factor \im {3} (\type {px_dist = dist / 3.0}), keeping relative
            error small (~1–8\percent\ depending on angle) while avoiding square
            roots or queues in inner loops.
        \stopitem
        \startitem
            Proximity / heatmap falloff: Turning distance \im {d} into coupling or
            heat via \im {\frac {1} {1 + d / r}} (rational falloff in
            scorepair/scankern) or \im {\exp(-d / r)} (exponential heat in
            chamfer/heatmap) is a standard way to get smooth, bounded influence
            over a characteristic pixel radius $r$ without hard cutoffs.
        \stopitem
    \stopitemize

\stopitem

\startitem Subpixel Scanline Rasterization & Winding Rule

    \startitemize
        \startitem
            Origins: Edge-list scanline rasterization with sorted X-intersections
            and non-zero winding numbers comes straight from classic 2D vector
            graphics (Foley & van Dam; Antikythera|/|FreeType|/|AGG style scanline
            pipelines).
        \stopitem
        \startitem
            Supersampling grid (grid × grid): Sampling subpixel row centers at
            (\typ {i + 0.5) / grid} (midpoint rule) and accumulating non-zero
            winding spans gives anti-aliased coverage in \typ {0 .. grid * grid},
            which maps cleanly to \typ {0 .. 255} bytes for bytemap output or
            \METAPOST\ display.
        \stopitem
        \startitem
            Cubic Bézier flattening: Evaluating Bernstein polynomials at steps
            intervals (\typ {t = j / steps}) is the simplest fixed-step
            flattening approach; adaptive subdivision (midpoint/de Casteljau
            flatness tests) is a common refinement if you ever want fewer edges
            on shallow curves or more on tight ones at huge target_height.
        \stopitem
    \stopitemize

\stopitem

\startitem Algorithmic Kerning & Optical Spacing

    \startitemize
        \startitem
            Origins: Automated/optical kerning and spacing in typography
            generally fall into two families:
            \startitemize
                \startitem
                    Contour / silhouette / distance-field methods: Measuring the
                    gap or overlap between adjacent glyph outlines/bitmaps across
                    candidate kerns and balancing a tightness / rhythm target
                    against minimum clearance and zero overlap (related to
                    optical spacing / Ikora-style visual coupling ideas and
                    distance-field layout).
                \stopitem
                \startitem
                    Calibrated baseline rhythm (calibrate_target_coupling): Using
                    repetitive reference pairs like "nn" and "HH" to measure the
                    font's natural stem/counter coupling and scaling that target
                    (coupling_ratio) is a pragmatic way to adapt spacing to the
                    font's weight and proportions rather than hardcoding a single
                    magic number for every typeface.
                \stopitem
            \stopitemize
        \stopitem
        \startitem
            Coarse-to-fine search (render.scankern): Scanning at coarse_step
            first and then refining within [seed_k - coarse_step, seed_k +
            coarse_step] at kern_step (taking only candidates that keep the inks
            min_gap apart) is standard 1D unimodal/grid search—fast, predictable, and
            easy to bound with kern_min / kern_max.
        \stopitem
    \stopitemize
\stopitem

\stopitemize

So, as with other graphic gems we use we're back in the previous century and the older books on my 
bookshelves. 

When we were playing with math corner accent identification, the runtime for the initial caching 
became longer and longer. So, after a few optimizations I wondered about more fundamental 
improvements, 

\starttyping
Prototype results (standalone, exact 3/4 chamfer, byte-exact output)

| size     | chamfer double | chamfer int32 | gain | heat exp | heat LUT | gain |
|---------:|---------------:|--------------:|-----:|---------:|---------:|-----:|
| 400²     | 3.2 ms         | 1.2 ms        | 2.8× | 1.8 ms   | 0.7 ms   | 2.5× |
| 800²     | 12.9 ms        | 5.1 ms        | 2.6× | 8.2 ms   | 2.4 ms   | 3.4× |
| 1600²    | 53.6 ms        | 20.3 ms       | 2.6× | 30.0 ms  | 9.6 ms   | 3.1× |

Measured in the engine (800² pair of ring glyphs):

| function  | before  | after   | gain |
|-----------|--------:|--------:|-----:|
| chamfer   | 27.9 ms | 11.2 ms | 2.5× |
| scorepair | 28.6 ms | 13.9 ms | 2.1× |
| scankern  | 81.8 ms | 49.7 ms | 1.6× |
\stoptyping 

So that is quite impressive and although we're talking of code that evolved over time so maybe not 
optimal, mistral did a good job. We did quite some benchmarks and looked at where there was something
to gain and in the process mistral cooked up an alternative rasterizer based on an active edge list 
that wasn't faster on fake shapes but in the end made us gain a little, so we kept it. 

In parallel we worked on the math fonts and kerns there so in the end we ended up with the code 
below being a combination of Gemini (initial), Claude (experiments), Codex (suggestions), Mistral 
(bettering) and Hans (whatever) code. All went in relative small steps, with lots of testing, 
suggesting, looking at results. Although at some point we will consider it good enough to expose 
to users we expect follow ups because, as any other complex subsystem, it can take years before 
we're satisfied. 

*/

typedef struct glyph_edge {
    double x0, y0, x1, y1;
    int    dir;
} glyph_edge;

typedef struct glyph_hit {
    double x;
    int    dir;
} glyph_hit;

typedef struct glyph_render_options {
    int    target_width;
    int    target_height;
    int    padding;
    int    grid;
    int    steps;
    int    flip_y;
    int    use_width;
    int    invert;
    int    ael;         /* experiment: active edge list rasterizer instead of the full rescan */
    double xoff;
    double yoff;
    double max_depth;   /* strut depth  (>= 0, in font units; 0 = none) */
    double max_height;  /* strut height (>= 0, in font units; 0 = none) */
} glyph_render_options;

typedef struct glyph_mapper {
    double llx, lly, urx, ury;
    double min_x, max_x, min_y, max_y;
    double scale;
    int    width;
    int    height;
    int    padding;
    int    flip_y;
    double xoff;
    double yoff;
} glyph_mapper;

typedef struct glyph_scratch {
    glyph_edge *edges;
    size_t      n_edges;
    size_t      cap_edges;
    double     *sub_offsets;
    int        *cov_row;
    glyph_hit  *hits;
    size_t      cap_hits;
    int         grid_pow2; /* set by the rasterizers: grid is a power of two */
} glyph_scratch;

static inline void glyph_to_pixel(
    const glyph_mapper *m, 
    double              x, 
    double              y, 
    double              *px, 
    double              *py
)
{
    double sx = x + m->xoff;
    double sy = y + m->yoff;
    *px = m->padding + (sx - m->min_x) * m->scale;
    *py = m->flip_y ? (m->padding + (m->max_y - sy) * m->scale) : (m->padding + (sy - m->min_y) * m->scale);
}

static inline void cubic_bezier_pt(
    double p0x, double p0y, double p1x, double p1y,
    double p2x, double p2y, double p3x, double p3y,
    double t, 
    double *ox, double *oy
)
{
    double mt  = 1.0 - t;
    double mt2 = mt * mt;
    double t2  = t * t;
    double a   = mt2 * mt;
    double b   = 3.0 * mt2 * t;
    double c   = 3.0 * mt * t2;
    double d   = t2 * t;
    *ox = a * p0x + b * p1x + c * p2x + d * p3x;
    *oy = a * p0y + b * p1y + c * p2y + d * p3y;
}

static void glyph_scratch_init(glyph_scratch *s)
{
    memset(s, 0, sizeof(*s));
}

static void glyph_scratch_free(glyph_scratch *s)
{
    /* we could memset to zero after freeing */
    if (s->edges)       { lmt_memory_free(s->edges);       s->edges       = NULL; }
    if (s->sub_offsets) { lmt_memory_free(s->sub_offsets); s->sub_offsets = NULL; }
    if (s->cov_row)     { lmt_memory_free(s->cov_row);     s->cov_row     = NULL; }
    if (s->hits)        { lmt_memory_free(s->hits);        s->hits        = NULL; }
    s->n_edges   = 0;
    s->cap_edges = 0;
    s->cap_hits  = 0;
}

static int glyph_push_edge(glyph_scratch *s, double x0, double y0, double x1, double y1)
{
    if (! isfinite(x0) || ! isfinite(y0) || ! isfinite(x1) || ! isfinite(y1) || y0 == y1) {
        return 1;
    }
    if (s->n_edges == s->cap_edges) {
        size_t     next_cap = s->cap_edges ? s->cap_edges * 2 : 64;
        glyph_edge *grown   = lmt_memory_realloc(s->edges, next_cap * sizeof(glyph_edge));
        if (!grown) {
            return 0;
        }
        s->edges     = grown;
        s->cap_edges = next_cap;
    }
    s->edges[s->n_edges++] = (glyph_edge) {
        .x0  = x0,
        .y0  = y0,
        .x1  = x1,
        .y1  = y1,
        .dir = (y1 > y0) ? 1 : -1,
    };
    return 1;
}

static double lua_table_num(lua_State *L, int tbl_idx, int key, double fallback)
{
    double v = fallback;
    lua_rawgeti(L, tbl_idx, key);
    if (lua_type(L, -1) == LUA_TNUMBER) {
        double candidate = lua_tonumber(L, -1);
        if (isfinite(candidate)) {
            v = candidate;
        }
    }
    lua_pop(L, 1);
    return v;
}

static double lua_opt_field_num(lua_State *L, int tbl_idx, const char *key, double fallback)
{
    double v = fallback;
    if (tbl_idx != 0 && lua_type(L, tbl_idx) == LUA_TTABLE) {
        lua_getfield(L, tbl_idx, key);
        if (lua_type(L, -1) == LUA_TNUMBER) {
            double candidate = lua_tonumber(L, -1);
            if (isfinite(candidate)) {
                v = candidate;
            }
        }
        lua_pop(L, 1);
    }
    return v;
}

static int read_glyph_options(lua_State *L, int idx, glyph_render_options *options)
{
    options->target_width  = 0;
    options->target_height = 24;
    options->padding       = 10;
    options->grid          = 4;
    options->steps         = 12;
    options->flip_y        = 1;
    options->use_width     = 1;
    options->invert        = 0;
    options->ael           = 0;
    options->xoff          = 0.0;
    options->yoff          = 0.0;
    options->max_depth     = 0.0;
    options->max_height    = 0.0;

    if (lua_type(L, idx) != LUA_TTABLE) {
        return 1;
    }

    lua_getfield(L, idx, "target_width");
    if (lua_type(L, -1) == LUA_TNUMBER) { 
        options->target_width = lmt_tointeger(L, -1); 
    }
    lua_pop(L, 1);

    lua_getfield(L, idx, "target_height");
    if (lua_type(L, -1) == LUA_TNUMBER) { 
        options->target_height = lmt_tointeger(L, -1); 
    }
    lua_pop(L, 1);

    lua_getfield(L, idx, "padding");
    if (lua_type(L, -1) == LUA_TNUMBER) { 
        options->padding = lmt_tointeger(L, -1); 
    }
    lua_pop(L, 1);

    lua_getfield(L, idx, "grid");
    if (lua_type(L, -1) == LUA_TNUMBER) { 
        options->grid = lmt_tointeger(L, -1); 
    }
    lua_pop(L, 1);

    lua_getfield(L, idx, "steps");
    if (lua_type(L, -1) == LUA_TNUMBER) { 
        options->steps = lmt_tointeger(L, -1); 
    }
    lua_pop(L, 1);

    lua_getfield(L, idx, "flip_y");
    if (lua_type(L, -1) == LUA_TBOOLEAN) { 
        options->flip_y = lua_toboolean(L, -1); 
    }
    lua_pop(L, 1);

    lua_getfield(L, idx, "use_width");
    if (lua_type(L, -1) == LUA_TBOOLEAN) { 
        options->use_width = lua_toboolean(L, -1); 
    }
    lua_pop(L, 1);

    lua_getfield(L, idx, "invert");
    if (lua_type(L, -1) == LUA_TBOOLEAN) {
        options->invert = lua_toboolean(L, -1);
 // } else if (lua_type(L, -1) == LUA_TNUMBER) { 
 //     options->invert = lmt_tointeger(L, -1) != 0;
    }
    lua_pop(L, 1);

    lua_getfield(L, idx, "ael");
    if (lua_type(L, -1) == LUA_TBOOLEAN) {
        options->ael = lua_toboolean(L, -1);
    }
    lua_pop(L, 1);

    lua_getfield(L, idx, "xoffset");
    if (lua_type(L, -1) == LUA_TNUMBER && isfinite(lua_tonumber(L, -1))) {
        options->xoff = lua_tonumber(L, -1);
    }
    lua_pop(L, 1);

    lua_getfield(L, idx, "yoffset");
    if (lua_type(L, -1) == LUA_TNUMBER && isfinite(lua_tonumber(L, -1))) {
        options->yoff = lua_tonumber(L, -1);
    }
    lua_pop(L, 1);

    /* looks redundant but we don't want to patch the original glyphs table */

    lua_getfield(L, idx, "offset");
    if (lua_type(L, -1) == LUA_TTABLE) {
        lua_getfield(L, -1, "x");
        if (lua_type(L, -1) == LUA_TNUMBER && options->xoff == 0.0 && isfinite(lua_tonumber(L, -1))) {
            options->xoff = lua_tonumber(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, -1, "y");
        if (lua_type(L, -1) == LUA_TNUMBER && options->yoff == 0.0 && isfinite(lua_tonumber(L, -1))) {
            options->yoff = lua_tonumber(L, -1);
        }
        lua_pop(L, 1);
    }
    lua_pop(L, 1);

    /* */

    options->max_depth  = lua_opt_field_num(L, idx, "max_depth",  lua_opt_field_num(L, idx, "depth",  0.0));
    options->max_height = lua_opt_field_num(L, idx, "max_height", lua_opt_field_num(L, idx, "height", 0.0));

    if (options->max_depth < 0.0)  { 
        options->max_depth  = 0.0; 
    }
    if (options->max_height < 0.0) { 
        options->max_height = 0.0; 
    }

    return 1;
}

static void build_mapper(
    const glyph_render_options *options,
    double                   adv,
    double                   bb_llx,
    double                   bb_lly,
    double                   bb_urx,
    double                   bb_ury,
    glyph_mapper            *m
)
{
    m->padding = options->padding < 0 ? 0 : (options->padding > 1024 ? 1024 : options->padding);
    m->flip_y  = options->flip_y;
    m->xoff    = isfinite(options->xoff) ? options->xoff : 0.0;
    m->yoff    = isfinite(options->yoff) ? options->yoff : 0.0;
    m->llx     = bb_llx + m->xoff;
    m->lly     = bb_lly + m->yoff;
    m->urx     = bb_urx + m->xoff;
    m->ury     = bb_ury + m->yoff;
    m->min_x   = options->use_width ? fmin(fmin(0.0, m->xoff), m->llx) : m->llx;
    m->max_x   = options->use_width ? fmax(adv + m->xoff, m->urx) : m->urx;
 // m->min_y   = m->lly;
 // m->max_y   = m->ury;

    double ref_min_y = m->lly;
    double ref_max_y = m->ury;

    if (options->max_depth > 0.0 || options->max_height > 0.0) {
        double strut_bot = -fabs(options->max_depth) + m->yoff;
        double strut_top =  fabs(options->max_height) + m->yoff;
        ref_min_y = (options->max_depth > 0.0)  ? fmin(m->lly, strut_bot) : m->lly;
        ref_max_y = (options->max_height > 0.0) ? fmax(m->ury, strut_top) : m->ury;
    }

    m->min_y = ref_min_y;
    m->max_y = ref_max_y;

    double span_x = fmax(m->max_x - m->min_x, 1.0);
    double span_y = fmax(m->max_y - m->min_y, 1.0);

    if (options->target_width > 0 && options->target_height > 0) {
        m->width       = options->target_width;
        m->height      = options->target_height;
        double inner_w = fmax((double) m->width  - 2.0 * m->padding, 1.0);
        double inner_h = fmax((double) m->height - 2.0 * m->padding, 1.0);
        m->scale       = fmin(inner_w / span_x, inner_h / span_y);
    } else {
        int    th      = options->target_height > 0 ? options->target_height : 24;
        double inner_h = fmax((double) th - 2.0 * m->padding, 1.0);
        m->scale       = inner_h / span_y;
        double raw_w   = span_x * m->scale + 2.0 * m->padding;
        m->width       = isfinite(raw_w) ? (int) ceil(raw_w) : 1;
        m->height      = th;
        if (m->width < 1) { 
            m->width = 1;
        }
        if (m->height < 1) {
            m->height = 1;
        }
    }
}

static int collect_glyph_segments(
    lua_State          *L,
    int                 seg_tbl_idx,
    const glyph_mapper *m,
    int                 steps,
    glyph_scratch      *s
)
{
    if (lua_type(L, seg_tbl_idx) != LUA_TTABLE) {
        return 1;
    }

    int    n_cmds      = (int) lua_rawlen(L, seg_tbl_idx);
    double cur_x       = 0.0;
    double cur_y       = 0.0;
    double start_x     = 0.0;
    double start_y     = 0.0;
    int    has_start   = 0;
    int    has_subpath = 0;

    for (int i = 1; i <= n_cmds; i++) {
        lua_rawgeti(L, seg_tbl_idx, i);
        if (lua_type(L, -1) == LUA_TTABLE) {
            int cmd_idx = lua_gettop(L);
            int len     = (int) lua_rawlen(L, cmd_idx);
            if (len >= 1) {
                lua_rawgeti(L, cmd_idx, len);
                const char *op = (lua_type(L, -1) == LUA_TSTRING) ? lua_tostring(L, -1) : NULL;
                if lmt_likely(op) {
                    if (strcmp(op, "m") == 0 && len >= 3) {
                        if (has_subpath && has_start && (cur_x != start_x || cur_y != start_y)) {
                            if (! glyph_push_edge(s, cur_x, cur_y, start_x, start_y)) {
                                lua_pop(L, 2);
                                return 0;
                            }
                        }
                        glyph_to_pixel(m, lua_table_num(L, cmd_idx, 1, 0.0), lua_table_num(L, cmd_idx, 2, 0.0), &cur_x, &cur_y);
                        start_x     = cur_x;
                        start_y     = cur_y;
                        has_start   = 1;
                        has_subpath = 1;
                    } else if (strcmp(op, "l") == 0 && len >= 3) {
                        if (! has_subpath) {
                            start_x     = cur_x;
                            start_y     = cur_y;
                            has_start   = 1;
                            has_subpath = 1;
                        }
                        double nx, ny;
                        glyph_to_pixel(m, lua_table_num(L, cmd_idx, 1, 0.0), lua_table_num(L, cmd_idx, 2, 0.0), &nx, &ny);
                        if (! glyph_push_edge(s, cur_x, cur_y, nx, ny)) {
                            lua_pop(L, 2);
                            return 0;
                        }
                        cur_x = nx;
                        cur_y = ny;
                    } else if (strcmp(op, "c") == 0 && len >= 7) {
                        if (! has_subpath) {
                            start_x     = cur_x;
                            start_y     = cur_y;
                            has_start   = 1;
                            has_subpath = 1;
                        }
                        double x1, y1, x2, y2, ex, ey;
                        glyph_to_pixel(m, lua_table_num(L, cmd_idx, 1, 0.0), lua_table_num(L, cmd_idx, 2, 0.0), &x1, &y1);
                        glyph_to_pixel(m, lua_table_num(L, cmd_idx, 3, 0.0), lua_table_num(L, cmd_idx, 4, 0.0), &x2, &y2);
                        glyph_to_pixel(m, lua_table_num(L, cmd_idx, 5, 0.0), lua_table_num(L, cmd_idx, 6, 0.0), &ex, &ey);
                        double sx = cur_x; 
                        double sy = cur_y;
                        double px = sx;
                        double py = sy;
                        for (int j = 1; j <= steps; j++) {
                            double t = (double) j / (double) steps;
                            double nx, ny;
                            cubic_bezier_pt(sx, sy, x1, y1, x2, y2, ex, ey, t, &nx, &ny);
                            if (! glyph_push_edge(s, px, py, nx, ny)) {
                                lua_pop(L, 2);
                                return 0;
                            }
                            px = nx;
                            py = ny;
                        }
                        cur_x = ex;
                        cur_y = ey;
                    } else if (strcmp(op, "close") == 0) {
                        if (has_subpath && has_start && (cur_x != start_x || cur_y != start_y)) {
                            if (! glyph_push_edge(s, cur_x, cur_y, start_x, start_y)) {
                                lua_pop(L, 2);
                                return 0;
                            }
                        }
                        cur_x       = start_x;
                        cur_y       = start_y;
                        has_subpath = 0;
                    }
                }

                lua_pop(L, 1); /* op */
            }
        }
        lua_pop(L, 1); /* cmd table */
    }
    if (has_subpath && has_start && (cur_x != start_x || cur_y != start_y)) {
        if (! glyph_push_edge(s, cur_x, cur_y, start_x, start_y)) {
            return 0;
        }
    }
    return 1;
}

static int glyph_hit_cmp_x(const void *a, const void *b)
{
    const glyph_hit *ha = (const glyph_hit *) a;
    const glyph_hit *hb = (const glyph_hit *) b;
    if (ha->x < hb->x) {
        return -1;
    }
    if (ha->x > hb->x) {
        return  1;
    }
    return 0;
}

/*tex Clamp a double to int range before casting (a plain cast is UB out of range). */
static inline int renderlib_clamp_to_int(double d)
{
    if (! isfinite(d)) {
        return 0;
    } else if (d >= (double) INT_MAX) {
        return INT_MAX;
    } else if (d <= (double) INT_MIN) {
        return INT_MIN;
    } else {
        return (int) d;
    }
}

static int glyph_init_subpixel_grid(glyph_scratch *s, int grid)
{
    s->sub_offsets = lmt_memory_malloc((size_t) grid * sizeof(double));
    if (!s->sub_offsets) {
        return 0;
    }
    for (int i = 0; i < grid; i++) {
        s->sub_offsets[i] = ((double) i + 0.5) / (double) grid;
    }
    return 1;
}

static int glyph_add_subrow_coverage(
    glyph_scratch *s,
    double         sy,
    int            width,
    int            grid,
    int            max_cov
)
{
    size_t n_hits = 0;

    for (size_t i = 0; i < s->n_edges; i++) {
        const glyph_edge *e = &s->edges[i];
        double y0 = e->y0;
        double y1 = e->y1;
        if ((y0 <= sy && sy < y1) || (y1 <= sy && sy < y0)) {
            if (n_hits == s->cap_hits) {
                size_t     next_cap = s->cap_hits ? s->cap_hits * 2 : 64;
                glyph_hit *grown    = lmt_memory_realloc(s->hits, next_cap * sizeof(glyph_hit));
                if (! grown) {
                    return 0;
                }
                s->hits     = grown;
                s->cap_hits = next_cap;
            }
            double t     = (sy - y0) / (y1 - y0);
            double x_hit = e->x0 + t * (e->x1 - e->x0);
            s->hits[n_hits++] = (glyph_hit) {
                .x   = x_hit,
                .dir = e->dir,
            };
        }
    }
    if (n_hits > 1) {
        qsort(s->hits, n_hits, sizeof(glyph_hit), glyph_hit_cmp_x);
        int winding = 0;
        for (size_t i = 0; i + 1 < n_hits; i++) {
            winding += s->hits[i].dir;
            if (winding != 0) {
                double x0    = s->hits[i].x;
                double x1    = s->hits[i + 1].x;
                int    x_min = (int) floor(x0);
                int    x_max = (int) floor(x1);
                if (x_min < 0) { 
                    x_min = 0;
                }
                if (x_max >= width) {
                    x_max = width - 1;
                }
                /* 
                    For a power-of-two grid the subpixel offsets are exact, so the sample count 
                    over [x0,x1) is a closed-form integer expression (see the AEL section for the 
                    derivation); other grids keep the per-sample loop.
                */
                double k0 = 0.0;
                double k1 = 0.0;
                if (s->grid_pow2) {
                    k0 = ceil(grid * x0 - 0.5);
                    k1 = ceil(grid * x1 - 0.5);
                }
                if (s->grid_pow2) {
                    for (int x = x_min; x <= x_max; x++) {
                        double lo = k0 - grid * x;
                        double hi = k1 - grid * x;
                        if (lo < 0.0) {
                            lo = 0.0;
                        } else if (lo > (double) grid) {
                            lo = (double) grid;
                        }
                        if (hi < 0.0) {
                            hi = 0.0;
                        } else if (hi > (double) grid) {
                            hi = (double) grid;
                        }
                        int c = (int) (hi - lo);
                        if (c > 0) {
                            int next_val = s->cov_row[x] + c;
                            s->cov_row[x] = (next_val > max_cov) ? max_cov : next_val;
                        }
                    }
                } else {
                    for (int x = x_min; x <= x_max; x++) {
                        int c = 0;
                        for (int r = 0; r < grid; r++) {
                            double sx = (double) x + s->sub_offsets[r];
                            if (x0 <= sx && sx < x1) {
                                c++;
                            }
                        }
                        if (c > 0) {
                            int next_val = s->cov_row[x] + c;
                            s->cov_row[x] = (next_val > max_cov) ? max_cov : next_val;
                        }
                    }
                }
            }
        }
    }
    return 1;
}

static int glyph_rasterize_to_bytemap(
    bytemap_data  *bm,
    glyph_scratch *s,
    int            grid,
    int            invert
)
{
    int width   = bm->nx;
    int height  = bm->ny;
    int max_cov = grid * grid;

    unsigned char bg = invert ? 0 : 255;
    memset(bm->data, bg, (size_t) width * (size_t) height);

    s->cov_row = lmt_memory_malloc((size_t) width * sizeof(int));
    if (! s->cov_row) {
        return 0;
    }

    s->grid_pow2 = (grid & (grid - 1)) == 0;

    for (int y = 0; y < height; y++) {
        memset(s->cov_row, 0, (size_t) width * sizeof(int));
        for (int r = 0; r < grid; r++) {
            double sy = (double) y + s->sub_offsets[r];
            if (! glyph_add_subrow_coverage(s, sy, width, grid, max_cov)) {
                return 0;
            }
        }
        unsigned char *dst = bm->data + (size_t) y * (size_t) width;
        for (int x = 0; x < width; x++) {
            int c = s->cov_row[x];
            if (c > 0) {
                if (c > max_cov) {
                    c = max_cov;
                }
                int cov_byte = (int) lround(((double) c / (double) max_cov) * 255.0);
                int out      = invert ? cov_byte : (255 - cov_byte);
                dst[x] = valid_byte(out);
            }
        }
    }

    return 1;
}

/*

    An alternative rasterizer based on an active edge list (AEL)

    Enabled with \type {ael = true} in the glyph options; the default stays the
    full rescan in \type {glyph_rasterize_to_bytemap} above so that both can be
    run and compared.

    Where the default rescans the whole edge list for every subrow of every
    pixel row (O(height * grid * edges)) and qsorts the hits from scratch, this
    variant keeps an active edge list per pixel row:

    - edges are bucketed once by the first pixel row they can cross;
    - at the start of a row the bucket is appended to the active list and edges
      that ended above the row are dropped (compaction in place, so the active
      list stays in edge order);
    - each subrow then only iterates the active list, and the x hits therefore
      enter the sort in the same relative order as in the default version.

    Seen from the side of a ring glyph (a middle row crosses 4 edges):

        .---------.
       /           \
      /    .---.    \
     |    /     \    |
    -X----X------X---X-     row y: the 4 crossings ARE the active list
     |    \     /    |
      \    '---'    /
       \           /
        '---------'

    and the bookkeeping (drop when ymax <= y, admit bucket[y]):

        e1 0.2-2.7   e2 1.4-4.8   e3 2.9-5.5   e4 0.6-3.3   e5 3.1-5.9

        row 0  admit {e1,e4}           active = {e1,e4}
        row 1  admit {e2}              active = {e1,e2,e4}
        row 2  admit {e3}              active = {e1,e2,e3,e4}
        row 3  admit {e5}     drop e1  active = {e2,e3,e4,e5}
        row 4                 drop e4  active = {e2,e3,e5}
        row 5                 drop e2  active = {e3,e5}

    The per-subrow crossing test, hit interpolation, qsort, winding walk and
    coverage accumulation below are copied verbatim from the default version,
    so the bytemap output is bit-for-bit identical; only the amount of work per
    subrow differs. Worth trying for large targets and complex outlines.

    Shared with the default version: for a power-of-two grid the subpixel
    offsets (g + 0.5)/grid are exact doubles, so with \tex {K = ceil(grid*x - 0.5)}
    the number of samples in [x0, x1) falling in pixel x is a closed form:
    clamp(ceil(grid*x1 - 0.5) - grid*x, 0, grid) -
    clamp(ceil(grid*x0 - 0.5) - grid*x, 0, grid). This replaces the per-sample
    inner loop (see the span coverage code in both rasterizers); grids that are
    no power of two keep the loop, as their offsets do not round exactly.

*/

static int glyph_rasterize_to_bytemap_ael(
    bytemap_data  *bm,
    glyph_scratch *s,
    int            grid,
    int            invert
)
{
    int width   = bm->nx;
    int height  = bm->ny;
    int max_cov = grid * grid;

    unsigned char bg = invert ? 0 : 255;
    memset(bm->data, bg, (size_t) width * (size_t) height);

    s->cov_row = lmt_memory_malloc((size_t) width * sizeof(int));
    if (! s->cov_row) {
        return 0;
    }

    s->grid_pow2 = (grid & (grid - 1)) == 0;

    /* bucket the edges by the first pixel row they can cross (clamped) */

    size_t n_edges = s->n_edges;
    int   *boffs  = lmt_memory_malloc(((size_t) height + 2) * sizeof(int));
    int   *fill   = lmt_memory_malloc(((size_t) height + 1) * sizeof(int));
    int   *bindx  = n_edges ? lmt_memory_malloc(n_edges * sizeof(int)) : NULL;
    int   *active = n_edges ? lmt_memory_malloc(n_edges * sizeof(int)) : NULL;
    if (! boffs || ! fill || (n_edges && (! bindx || ! active))) {
        if (boffs)  { lmt_memory_free(boffs);  }
        if (fill)   { lmt_memory_free(fill);   }
        if (bindx)  { lmt_memory_free(bindx);  }
        if (active) { lmt_memory_free(active); }
        return 0;
    }

    memset(boffs, 0, ((size_t) height + 2) * sizeof(int));
    for (size_t i = 0; i < n_edges; i++) {
        const glyph_edge *e = &s->edges[i];
        double ymin = e->y0 < e->y1 ? e->y0 : e->y1;
        int    row  = (int) floor(ymin);
        if (row < 0) {
            row = 0;
        } else if (row >= height) {
            continue; /* starts below the bitmap, never crossed */
        }
        boffs[row + 1]++;
    }
    for (int y = 0; y < height; y++) {
        boffs[y + 1] += boffs[y];
    }
    for (int y = 0; y < height; y++) {
        fill[y] = boffs[y];
    }
    for (size_t i = 0; i < n_edges; i++) {
        const glyph_edge *e = &s->edges[i];
        double ymin = e->y0 < e->y1 ? e->y0 : e->y1;
        int    row  = (int) floor(ymin);
        if (row < 0) {
            row = 0;
        } else if (row >= height) {
            continue;
        }
        bindx[fill[row]++] = (int) i;
    }

    size_t n_active = 0;

    for (int y = 0; y < height; y++) {

        /* drop edges that ended at or above this row, then admit the bucket */

        size_t keep = 0;
        for (size_t a = 0; a < n_active; a++) {
            const glyph_edge *e = &s->edges[active[a]];
            double ymax = e->y0 > e->y1 ? e->y0 : e->y1;
            if (ymax > (double) y) {
                active[keep++] = active[a];
            }
        }
        n_active = keep;
        for (int b = boffs[y]; b < boffs[y + 1]; b++) {
            active[n_active++] = bindx[b];
        }

        memset(s->cov_row, 0, (size_t) width * sizeof(int));

        for (int r = 0; r < grid; r++) {
            double sy = (double) y + s->sub_offsets[r];
            size_t n_hits = 0;
            for (size_t a = 0; a < n_active; a++) {
                const glyph_edge *e = &s->edges[active[a]];
                double y0 = e->y0;
                double y1 = e->y1;
                if ((y0 <= sy && sy < y1) || (y1 <= sy && sy < y0)) {
                    if (n_hits == s->cap_hits) {
                        size_t     next_cap = s->cap_hits ? s->cap_hits * 2 : 64;
                        glyph_hit *grown    = lmt_memory_realloc(s->hits, next_cap * sizeof(glyph_hit));
                        if (! grown) {
                            lmt_memory_free(boffs);
                            lmt_memory_free(fill);
                            lmt_memory_free(bindx);
                            lmt_memory_free(active);
                            return 0;
                        }
                        s->hits     = grown;
                        s->cap_hits = next_cap;
                    }
                    double t     = (sy - y0) / (y1 - y0);
                    double x_hit = e->x0 + t * (e->x1 - e->x0);
                    s->hits[n_hits++] = (glyph_hit) {
                        .x   = x_hit,
                        .dir = e->dir,
                    };
                }
            }
            if (n_hits > 1) {
                qsort(s->hits, n_hits, sizeof(glyph_hit), glyph_hit_cmp_x);
                int winding = 0;
                for (size_t i = 0; i + 1 < n_hits; i++) {
                    winding += s->hits[i].dir;
                    if (winding != 0) {
                        double x0    = s->hits[i].x;
                        double x1    = s->hits[i + 1].x;
                        int    x_min = (int) floor(x0);
                        int    x_max = (int) floor(x1);
                        if (x_min < 0) {
                            x_min = 0;
                        }
                        if (x_max >= width) {
                            x_max = width - 1;
                        }
                        /* same closed-form sample count as the default rasterizer */
                        double k0 = 0.0;
                        double k1 = 0.0;
                        if (s->grid_pow2) {
                            k0 = ceil(grid * x0 - 0.5);
                            k1 = ceil(grid * x1 - 0.5);
                        }
                        if (s->grid_pow2) {
                            for (int x = x_min; x <= x_max; x++) {
                                double lo = k0 - grid * x;
                                double hi = k1 - grid * x;
                                if (lo < 0.0) {
                                    lo = 0.0;
                                } else if (lo > (double) grid) {
                                    lo = (double) grid;
                                }
                                if (hi < 0.0) {
                                    hi = 0.0;
                                } else if (hi > (double) grid) {
                                    hi = (double) grid;
                                }
                                int c = (int) (hi - lo);
                                if (c > 0) {
                                    int next_val = s->cov_row[x] + c;
                                    s->cov_row[x] = (next_val > max_cov) ? max_cov : next_val;
                                }
                            }
                        } else {
                            for (int x = x_min; x <= x_max; x++) {
                                int c = 0;
                                for (int g = 0; g < grid; g++) {
                                    double sx = (double) x + s->sub_offsets[g];
                                    if (x0 <= sx && sx < x1) {
                                        c++;
                                    }
                                }
                                if (c > 0) {
                                    int next_val = s->cov_row[x] + c;
                                    s->cov_row[x] = (next_val > max_cov) ? max_cov : next_val;
                                }
                            }
                        }
                    }
                }
            }
        }

        unsigned char *dst = bm->data + (size_t) y * (size_t) width;
        for (int x = 0; x < width; x++) {
            int c = s->cov_row[x];
            if (c > 0) {
                if (c > max_cov) {
                    c = max_cov;
                }
                int cov_byte = (int) lround(((double) c / (double) max_cov) * 255.0);
                int out      = invert ? cov_byte : (255 - cov_byte);
                dst[x] = valid_byte(out);
            }
        }
    }

    lmt_memory_free(boffs);
    lmt_memory_free(fill);
    lmt_memory_free(bindx);
    lmt_memory_free(active);

    return 1;
}

/*
    two-pass chamfer distance in pixel units (1 chamfer unit = 1/3 px). `mask` has length `w * h`
    (`1` = feature/ink pixel, `0` = background). `out_px_dist` receives `w * h` pixel distances

    The two passes run in integer chamfer units (1 unit = 1/3 px), which halves the memory
    traffic of this bottleneck; all propagated sums are exact integers, so the pixel distances
    that come out are identical to the previous double-precision version (some 2.6x faster).
*/

static int chamfer_px_from_mask(const unsigned char *mask, int w, int h, double *out_px_dist)
{
    const int INF_UNITS = 1 << 29;
    size_t n = (size_t) w * (size_t) h;
    int *dist = lmt_memory_malloc(n * sizeof(int));
    if (! dist) {
        return 0;
    }

    for (size_t i = 0; i < n; i++) {
        dist[i] = mask[i] ? 0 : INF_UNITS;
    }

    for (int y = 0; y < h; y++) {
        size_t row = (size_t) y * (size_t) w;
        for (int x = 0; x < w; x++) {
            size_t idx = row + (size_t) x;
            int d      = dist[idx];
            if (x > 0) {
                int v = dist[idx - 1] + 3;
                if (v < d) {
                    d = v;
                }
            }
            if (y > 0) {
                size_t prev_row = row - (size_t) w;
                int v           = dist[prev_row + (size_t) x] + 3;
                if (v < d) {
                    d = v;
                }
                if (x > 0) {
                    int v2 = dist[prev_row + (size_t) x - 1] + 4;
                    if (v2 < d) {
                        d = v2;
                    }
                }
                if (x < w - 1) {
                    int v3 = dist[prev_row + (size_t) x + 1] + 4;
                    if (v3 < d) {
                        d = v3;
                    }
                }
            }
            dist[idx] = d;
        }
    }

    for (int y = h - 1; y >= 0; y--) {
        size_t row = (size_t) y * (size_t) w;
        for (int x = w - 1; x >= 0; x--) {
            size_t idx = row + (size_t) x;
            int d      = dist[idx];
            if (x < w - 1) {
                int v = dist[idx + 1] + 3;
                if (v < d) {
                    d = v;
                }
            }
            if (y < h - 1) {
                size_t next_row = row + (size_t) w;
                int v1          = dist[next_row + (size_t) x] + 3;
                if (v1 < d) {
                    d = v1;
                }
                if (x < w - 1) {
                    int v2 = dist[next_row + (size_t) x + 1] + 4;
                    if (v2 < d) {
                        d = v2;
                    }
                }
                if (x > 0) {
                    int v3 = dist[next_row + (size_t) x - 1] + 4;
                    if (v3 < d) {
                        d = v3;
                    }
                }
            }
            dist[idx] = d;
        }
    }

    for (size_t i = 0; i < n; i++) {
        out_px_dist[i] = (double) dist[i] / 3.0;
    }

    lmt_memory_free(dist);
    return 1;
}

/*tex

    The proximity heat turns a distance into \type {exp(-d * inv_r)} and quantizes to a byte,
    so a table over \type {t = d * inv_r} in \type {[0, 8]} with linear interpolation gives the
    same bytes (beyond 8 the byte rounds to zero) at a fraction of the cost of the per-pixel
    \type {exp} call.

*/

#define RENDER_HEAT_LUT_SIZE 8192
#define RENDER_HEAT_T_MAX    8.0

typedef struct render_heat_lut {
    double value[RENDER_HEAT_LUT_SIZE + 1];
    double scale;
} render_heat_lut;

/*tex

    The table only depends on the fixed \type {T_MAX}, not on the radius, so it is
    shared and initialized once (the flag avoids a rebuild on every call).

*/

static render_heat_lut render_heat_lut_table;
static int            render_heat_lut_ready = 0;

static const render_heat_lut *render_heat_lut_shared(void)
{
    if (! render_heat_lut_ready) {
        render_heat_lut_table.value[0] = 1.0;
        for (int i = 1; i <= RENDER_HEAT_LUT_SIZE; i++) {
            render_heat_lut_table.value[i] = exp(- (double) i * (RENDER_HEAT_T_MAX / RENDER_HEAT_LUT_SIZE));
        }
        render_heat_lut_table.scale = ((double) RENDER_HEAT_LUT_SIZE) / RENDER_HEAT_T_MAX;
        render_heat_lut_ready = 1;
    }
    return &render_heat_lut_table;
}

static inline double render_heat_lut_get(const render_heat_lut *lut, double t)
{
    if (t <= 0.0) {
        return 1.0;
    }
    double f = t * lut->scale;
    if (f >= RENDER_HEAT_LUT_SIZE) {
        return 0.0;
    }
    int    k  = (int) f;
    double fr = f - (double) k;
    return lut->value[k] + fr * (lut->value[k + 1] - lut->value[k]);
}

static bytemap_data *alloc_bytemap_userdata(lua_State *L, int nx, int ny, int nz)
{
    if (! bytemap_okay(nx, ny, nz)) {
        return NULL;
    }
    bytemap_data *bm = lua_newuserdatauv(L, sizeof(bytemap_data), 0);
    if (! bm) {
        return NULL;
    }
    lua_get_metatablelua(bytemap_instance);
    lua_setmetatable(L, -2);
    memset(bm, 0, sizeof(bytemap_data)); /* userdata is uninitialized: no stale data pointer */
    bytemap_allocate(bm, nx, ny, nz, NULL);
    if (! bm->data) {
        lua_pop(L, 1);
        return NULL;
    }
    return bm;
}

static int renderlib_glyph(lua_State *L)
{
    if (lua_type(L, 1) != LUA_TTABLE) {
        return 0;
    }

    int top_before = lua_gettop(L);

    glyph_render_options options;
    read_glyph_options(L, 2, &options);

    lua_getfield(L, 1, "glyph");
    int glyph_idx = 1;
    if (lua_type(L, -1) == LUA_TTABLE) {
        glyph_idx = lua_gettop(L);
        lua_getfield(L, 1, "xoffset");
        if (lua_type(L, -1) == LUA_TNUMBER && isfinite(lua_tonumber(L, -1))) {
            options.xoff = lua_tonumber(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, 1, "yoffset");
        if (lua_type(L, -1) == LUA_TNUMBER && isfinite(lua_tonumber(L, -1))) {
            options.yoff = lua_tonumber(L, -1);
        }
    }
    lua_pop(L, 1);

    double adv = 500.0;
    lua_getfield(L, glyph_idx, "width");
    if (lua_type(L, -1) == LUA_TNUMBER) {
        double w = lua_tonumber(L, -1);
        if (isfinite(w) && w > 0.0) {
            adv = w;
        }
    }
    lua_pop(L, 1);

    double bb_llx = fmin(0.0, adv);
    double bb_lly = -200.0;
    double bb_urx = fmax(0.0, adv);
    double bb_ury = 750.0;

    lua_getfield(L, glyph_idx, "boundingbox");
    if (lua_type(L, -1) == LUA_TTABLE) {
        int bb_idx = lua_gettop(L);
        if (lua_rawlen(L, bb_idx) >= 4) {
            bb_llx = lua_table_num(L, bb_idx, 1, bb_llx);
            bb_lly = lua_table_num(L, bb_idx, 2, bb_lly);
            bb_urx = lua_table_num(L, bb_idx, 3, bb_urx);
            bb_ury = lua_table_num(L, bb_idx, 4, bb_ury);
            if (bb_urx < bb_llx) { 
                double tmp = bb_llx; 
                bb_llx = bb_urx; 
                bb_urx = tmp; 
            }
            if (bb_ury < bb_lly) { 
                double tmp = bb_lly; 
                bb_lly = bb_ury; 
                bb_ury = tmp; 
            }
            if (bb_llx == bb_urx) { 
                bb_urx = bb_llx + fmax(adv, 1.0);
            }
            if (bb_lly == bb_ury) {
                bb_ury = bb_lly + 1.0;
            }
        }
    }
    lua_pop(L, 1);

    glyph_mapper mapper;
    build_mapper(&options, adv, bb_llx, bb_lly, bb_urx, bb_ury, &mapper);

    if (! bytemap_okay(mapper.width, mapper.height, 1)) {
        lua_settop(L, top_before);
        return 0;
    }

    int grid  = options.grid  < 1 ? 1 : (options.grid  > 64   ? 64   : options.grid);
    int steps = options.steps < 1 ? 1 : (options.steps > 1024 ? 1024 : options.steps);

    glyph_scratch scratch;
    glyph_scratch_init(&scratch);

    bytemap_data *bm      = NULL;
    int           ok      = 0;
    int           seg_idx = 0;

    double base_y_font = mapper.yoff; /* baseline y=0 shifted by yoff */
    double base_py = mapper.flip_y
        ? ((double) mapper.padding + (mapper.max_y - base_y_font) * mapper.scale)
        : ((double) mapper.padding + (base_y_font - mapper.min_y) * mapper.scale);
    double base_px = (double) mapper.padding + (mapper.xoff - mapper.min_x) * mapper.scale; /* origin x=0 shifted by xoff */

    if (! glyph_init_subpixel_grid(&scratch, grid)) {
        goto cleanup;
    }

    lua_getfield(L, glyph_idx, "segments");
    seg_idx = lua_gettop(L);
    if (! collect_glyph_segments(L, seg_idx, &mapper, steps, &scratch)) {
        lua_pop(L, 1);
        goto cleanup;
    }
    lua_pop(L, 1);

    bm = alloc_bytemap_userdata(L, mapper.width, mapper.height, 1);

    if (! bm) {
        goto cleanup;
    }

 // bm->ox      = isfinite(mapper.xoff) ? (int) lround(mapper.xoff) : 0;
    bm->ox      = isfinite(base_px) ? (int) lround(base_px) : 0;
 // bm->oy      = isfinite(mapper.yoff) ? (int) lround(mapper.yoff) : 0;
    bm->oy      = (int) lround(base_py);
    bm->usage   = bytemap_usage_glyph;
    bm->scale   = mapper.scale;
    bm->advance = adv;

    if (! (options.ael
        ? glyph_rasterize_to_bytemap_ael(bm, &scratch, grid, options.invert)
        : glyph_rasterize_to_bytemap    (bm, &scratch, grid, options.invert))) {
        goto cleanup;
    }

    lua_insert(L, top_before + 1);
    lua_settop(L, top_before + 1);
    ok = 1;

  cleanup:
    glyph_scratch_free(&scratch);
    if (! ok) {
        if (bm && bm->data) {
            lmt_memory_free(bm->data);
            bm->data = NULL;
        }
        lua_settop(L, top_before);
        return 0;
    }
    return 1;
}

/* 
    render.chamfer(bm, options) -> bytemap : 
    
    computes proximity heat (default) or distance map from a 1-channel bytemap. 
*/

static int renderlib_chamfer(lua_State *L)
{
    bytemap_data *src = bytemaplib_valid(L, 1);
    if (! src || ! src->data || src->nz < 1 || src->nx < 1 || src->ny < 1) {
        return 0;
    }

    int    options_idx   = (lua_type(L, 2) == LUA_TTABLE) ? 2 : 0;
    double ink_threshold = lua_opt_field_num(L, options_idx, "ink_threshold", 0.25);
    double radius        = lua_opt_field_num(L, options_idx, "radius",        12.0);
    double max_dist      = lua_opt_field_num(L, options_idx, "max_dist",      0.0);
    int    as_heat       = 1;

    if (options_idx) {
        lua_getfield(L, options_idx, "heat");
        if (lua_type(L, -1) == LUA_TBOOLEAN) {
            as_heat = lua_toboolean(L, -1);
        }
        lua_pop(L, 1);
    }

    int    w      = src->nx;
    int    h      = src->ny;
    int    stride = src->nz;
    size_t n      = (size_t) w * (size_t) h;

    unsigned char threshold_byte = (unsigned char) lround(fmax(0.0, fmin(1.0, ink_threshold)) * 255.0);

    unsigned char *mask    = lmt_memory_malloc(n);
    double        *px_dist = lmt_memory_malloc(n * sizeof(double));
    if (! mask || ! px_dist) {
        if (mask) {
            lmt_memory_free(mask);
        }
        if (px_dist) { 
            lmt_memory_free(px_dist);
        }
        return 0;
    }

    for (size_t i = 0; i < n; i++) {
        mask[i] = (src->data[i * (size_t) stride] >= threshold_byte) ? 1 : 0;
    }

    if (!chamfer_px_from_mask(mask, w, h, px_dist)) {
        lmt_memory_free(mask);
        lmt_memory_free(px_dist);
        return 0;
    }

    bytemap_data *out = alloc_bytemap_userdata(L, w, h, 1);
    if (! out) {
        lmt_memory_free(mask);
        lmt_memory_free(px_dist);
        return 0;
    }

    out->ox      = src->ox;
    out->oy      = src->oy;
    out->usage   = bytemap_usage_unset;
    out->scale   = src->scale;
    out->advance = src->advance;

    double inv_r  = 1.0 / fmax(radius, 0.001);
    double m_dist = max_dist > 0.0 ? max_dist : fmax(radius * 4.0, 1.0);

    const render_heat_lut *heat_lut = as_heat ? render_heat_lut_shared() : NULL;

    for (size_t i = 0; i < n; i++) {
        double d = px_dist[i];
        double v = as_heat ? render_heat_lut_get(heat_lut, d * inv_r) : (1.0 - fmin(d, m_dist) / m_dist);
        int    b = (int) lround(fmax(0.0, fmin(1.0, v)) * 255.0);
        out->data[i] = valid_byte(b);
    }

    lmt_memory_free(mask);
    lmt_memory_free(px_dist);
    return 1;
}

/* the max over the channels at a pixel, so that 1-channel and multi-channel maps agree */

static inline int bytemap_pixel_byte(const bytemap_data *bm, const unsigned char *px)
{
    int v = (int) px[0];
    for (int c = 1; c < bm->nz; c++) {
        if ((int) px[c] > v) {
            v = (int) px[c];
        }
    }
    return v;
}

/* whether row y of a bytemap has ink */

static inline int bytemap_row_has_ink(const bytemap_data *bm, int y, unsigned char threshold_byte)
{
    if (y >= 0 && y < bm->ny) {
        int    s   = bm->nz > 0 ? bm->nz : 1;
        size_t row = (size_t) y * (size_t) bm->nx * (size_t) s;
        for (int x = 0; x < bm->nx; x++) {
            if (bm->data[row + (size_t) x * (size_t) s] >= threshold_byte) {
                return 1;
            }
        }
    }
    return 0;
}

/* 
    render.scorepair(bm1, bm2, kern, options) -> score, info_table

    evaluates the coupling between two pre-rendered 1-channel glyph bytemaps (`bm1` and
    `bm2`) at `kern` (in font units): the score is how far the mean coupling of the edge
    pixels of `bm2` is from `target_coupling`, and the info table has `avg_coupling`,
    `active_rows` and `distance`, the smallest distance of these pixels to the ink of `bm1`
    in pixels (zero when the inks overlap); the mean only counts the rows where `bm1` has
    ink too (all rows when there are none such), as in the pairs that set the target (n n,
    H H), so that the descender of a y next to a T does not count as white between them;
    with `samples` the info table also has `x_px`, the column of `bm2` in `bm1`, and
    `samples`: per sampled pixel of `bm2` its `x` (a column of `bm1`), `y`, `distance` to
    the ink of `bm1` in pixels and `shared` (in such a row), for visualizing
*/

static int renderlib_scorepair(lua_State *L)
{
    bytemap_data *bm1 = bytemaplib_valid(L, 1);
    bytemap_data *bm2 = bytemaplib_valid(L, 2);

    if (! bm1 || ! bm2 || ! bm1->data || ! bm2->data || bm1->nx < 1 || bm1->ny < 1 || bm2->nx < 1 || bm2->ny < 1) {
        return 0;
    }

    double kern        = (lua_type(L, 3) == LUA_TNUMBER && isfinite(lua_tonumber(L, 3))) ? lua_tonumber(L, 3) : 0.0;
    int    options_idx = (lua_type(L, 4) == LUA_TTABLE) ? 4 : 0;

    int h1    = bm1->ny;
    int h2    = bm2->ny;
    int h_ref = h1 > h2 ? h1 : h2;

    double scale = lua_opt_field_num(L, options_idx, "scale", (bm1->scale > 0.0 && isfinite(bm1->scale)) ? bm1->scale : 1.0);
    if (scale <= 0.0 || ! isfinite(scale)) {
        scale = 1.0;
    }

    double adv1 = (bm1->advance > 0.0 && isfinite(bm1->advance)) ? bm1->advance : ((double) bm1->nx / scale);
    adv1 = lua_opt_field_num(L, options_idx, "advance1", adv1);

    double ink_threshold   = lua_opt_field_num(L, options_idx, "ink_threshold",      0.25);
    double radius_px       = lua_opt_field_num(L, options_idx, "coupling_radius_px", fmax(6.0, (double) h_ref * 0.14));
    double target_coupling = lua_opt_field_num(L, options_idx, "target_coupling",    0.45);
    double origin_shift_px = lua_opt_field_num(L, options_idx, "origin_shift_px",    0.0);

    int    has_edge_depth = 0;
    double edge_depth_px  = 0.0;
    int    is_logo        = 0;
    int    samples        = 0;

    if (options_idx) {
        lua_getfield(L, options_idx, "edge_depth_px");
        if (lua_type(L, -1) == LUA_TNUMBER && isfinite(lua_tonumber(L, -1))) {
            has_edge_depth = 1;
            edge_depth_px  = lua_tonumber(L, -1);
        }
        lua_pop(L, 1);

        lua_getfield(L, options_idx, "logo");
        if (lua_type(L, -1) == LUA_TBOOLEAN && lua_toboolean(L, -1)) is_logo = 1;
        lua_pop(L, 1);

        lua_getfield(L, options_idx, "samples");
        samples = lua_toboolean(L, -1);
        lua_pop(L, 1);
    }

    unsigned char threshold_byte = (unsigned char) lround(fmax(0.0, fmin(1.0, ink_threshold)) * 255.0);

    int w1  = bm1->nx;
    int w2  = bm2->nx;
    int dx2 = renderlib_clamp_to_int(floor(adv1 * scale + kern * scale + origin_shift_px + 0.5));

    /* the canvas holds the left glyph and the right one at this kern */

    int canvas_min_x = dx2 < 0 ? dx2 : 0;
    int canvas_max_x = w1 > dx2 + w2 ? w1 : dx2 + w2;
    int cw           = canvas_max_x - canvas_min_x;
    int ch           = h_ref;

    if (cw < 1) {
        cw = 1;
    }
    if (ch < 1) {
        ch = 1;
    }

    size_t         cn    = (size_t) cw * (size_t) ch;
    unsigned char *mask1 = lmt_memory_malloc(cn);
    double        *dist1 = lmt_memory_malloc(cn * sizeof(double));
    if (! mask1 || ! dist1) {
        if (mask1) { 
            lmt_memory_free(mask1);
        }
        if (dist1) { 
            lmt_memory_free(dist1);
        }
        return 0;
    }

    memset(mask1, 0, cn);

    int ox1 = -canvas_min_x;
    int s1  = bm1->nz > 0 ? bm1->nz : 1;

    for (int y = 0; y < h1 && y < ch; y++) {
        size_t src_row = (size_t) y * (size_t) w1 * (size_t) s1;
        size_t dst_row = (size_t) y * (size_t) cw;
        for (int x = 0; x < w1; x++) {
            int dx = ox1 + x;
            if (dx >= 0 && dx < cw && bm1->data[src_row + (size_t) x * (size_t) s1] >= threshold_byte) {
                mask1[dst_row + (size_t) dx] = 1;
            }
        }
    }

    if (!chamfer_px_from_mask(mask1, cw, ch, dist1)) {
        lmt_memory_free(mask1);
        lmt_memory_free(dist1);
        return 0;
    }
    lmt_memory_free(mask1);

    /* the rows of bm1 with ink, precomputed once instead of scanned per row of bm2 */

    unsigned char *ink1 = lmt_memory_malloc((size_t) h1);
    if (! ink1) {
        lmt_memory_free(dist1);
        return 0;
    }
    for (int y = 0; y < h1; y++) {
        ink1[y] = (unsigned char) bytemap_row_has_ink(bm1, y, threshold_byte);
    }

    int    s2           = bm2->nz > 0 ? bm2->nz : 1;
    double min_distance = INFINITY;
    double coupling_sum = 0.0;
    double shared_sum   = 0.0;
    size_t n_samples    = 0;
    size_t n_shared     = 0;
    int    active_rows  = 0;
    double inv_r        = 1.0 / fmax(radius_px, 0.001);
    int    samples_idx  = 0;

    if (samples) {
        /* this table stays on the stack until the result is made */
        lua_newtable(L);
        samples_idx = lua_gettop(L);
    }

    for (int y = 0; y < h2; y++) {
        size_t r2 = (size_t) y * (size_t) w2 * (size_t) s2;
        size_t n0 = n_samples;
        int first_x = -1;
        if (has_edge_depth) {
            for (int x = 0; x < w2; x++) {
                if (bm2->data[r2 + (size_t) x * (size_t) s2] >= threshold_byte) {
                    first_x = x;
                    break;
                }
            }
            if (first_x < 0) {
                continue;
            }
        }
        int max_x_in_row = has_edge_depth
            ? (int) fmin((double) (w2 - 1), floor((double) first_x + edge_depth_px))
            : (w2 - 1);
        int shared = (y < h1) ? ink1[y] : 0;

        for (int x = 0; x <= max_x_in_row; x++) {
            unsigned char b2 = bm2->data[r2 + (size_t) x * (size_t) s2];
            if (b2 >= threshold_byte) {
                n_samples++;
                if (shared) {
                    n_shared++;
                }
                int cx = dx2 + x - canvas_min_x;
                int cy = y;
                if (cx >= 0 && cx < cw && cy >= 0 && cy < ch) {
                    double d = dist1[(size_t) cy * (size_t) cw + (size_t) cx];
                    double c = 1.0 / (1.0 + fmax(0.0, d) * inv_r);
                    if (d < min_distance) {
                        min_distance = d;
                    }
                    coupling_sum += c;
                    if (shared) {
                        shared_sum += c;
                    }
                    if (samples_idx) {
                        lua_createtable(L, 0, 4);
                        lua_pushinteger(L, dx2 + x); lua_setfield(L, -2, "x");
                        lua_pushinteger(L, y);       lua_setfield(L, -2, "y");
                        lua_pushnumber (L, d);       lua_setfield(L, -2, "distance");
                        lua_pushboolean(L, shared);  lua_setfield(L, -2, "shared");
                        lua_rawseti(L, samples_idx, (lua_Integer) n_samples);
                    }
                }
            }
        }
        if (n_samples > n0) {
            active_rows++;
        }
    }

    lmt_memory_free(dist1);
    lmt_memory_free(ink1);

    double avg_coupling = (n_shared  > 0) ? (shared_sum   / (double) n_shared)
                        : (n_samples > 0) ? (coupling_sum / (double) n_samples) : 0.0;
    double score        = is_logo ? fmax(0.0, target_coupling - avg_coupling) : fabs(avg_coupling - target_coupling);

    lua_pushnumber(L, score);
    lua_createtable(L, 0, 3);
    lua_pushnumber(L, avg_coupling);
    lua_setfield(L, -2, "avg_coupling");
    lua_pushinteger(L, active_rows);
    lua_setfield(L, -2, "active_rows");
    lua_pushnumber(L, min_distance);
    lua_setfield(L, -2, "distance");
    if (samples_idx) {
        lua_pushinteger(L, dx2);
        lua_setfield(L, -2, "x_px");
        lua_pushvalue(L, samples_idx);
        lua_setfield(L, -2, "samples");
    }
    return 2;
}

/* 
    render.heatmap(placements, options) -> bytemap

    |placements| is an array of { bytemap = ..., x_px = ... }.
    Composites placed glyphs onto a shared canvas of height |target_height| (or max bm->ny) and
    returns a 1-channel chamfer proximity heatmap bytemap. 
*/

static int renderlib_heatmap(lua_State *L)
{
    if (lua_type(L, 1) != LUA_TTABLE) {
        return 0;
    }

    int n_items = (int) lua_rawlen(L, 1);
    if (n_items < 1) {
        return 0;
    }

    int           options_idx    = (lua_type(L, 2) == LUA_TTABLE) ? 2 : 0;
    double        ink_threshold  = lua_opt_field_num(L, options_idx, "ink_threshold", 0.25);
    double        radius         = lua_opt_field_num(L, options_idx, "radius", 12.0);
    int           opt_h          = renderlib_clamp_to_int(lround(lua_opt_field_num(L, options_idx, "target_height", 0.0)));
    unsigned char threshold_byte = (unsigned char) lround(fmax(0.0, fmin(1.0, ink_threshold)) * 255.0);

    int min_x_px = 0;
    int max_x_px = 1;
    int max_h    = opt_h > 0 ? opt_h : 1;

    /* the first valid bytemap provides the baseline row and scale of the canvas */

    int    out_oy_set = 0;
    int    out_oy     = 0;
    double out_scale  = 1.0;

    for (int i = 1; i <= n_items; i++) {
        lua_rawgeti(L, 1, i);
        if (lua_type(L, -1) == LUA_TTABLE) {
            lua_getfield(L, -1, "bytemap");
            bytemap_data *bm = bytemaplib_valid(L, -1);
            lua_pop(L, 1);
            if (bm && bm->data && bm->nx > 0 && bm->ny > 0) {
                int x_px = renderlib_clamp_to_int(lround(lua_opt_field_num(L, -1, "x_px", 0.0)));
                if (x_px < min_x_px) {
                    min_x_px = x_px;
                }
                if (x_px + bm->nx > max_x_px) {
                    max_x_px = x_px + bm->nx;
                }
                if (opt_h <= 0 && bm->ny > max_h) {
                    max_h = bm->ny;
                }
                if (! out_oy_set) {
                    out_oy     = bm->oy;
                    out_scale  = (bm->scale > 0.0 && isfinite(bm->scale)) ? bm->scale : 1.0;
                    out_oy_set = 1;
                }
            }
        }
        lua_pop(L, 1); /* pop entry */
    }

    int shift_x = -min_x_px;
    int width   = max_x_px - min_x_px;
    int height  = max_h;

    if (width < 1) { 
        width = 1;
    }
    if (height < 1) { 
        height = 1;
    }

    size_t         n       = (size_t) width * (size_t) height;
    unsigned char *mask    = lmt_memory_malloc(n);
    double        *px_dist = lmt_memory_malloc(n * sizeof(double));

    if (! mask || ! px_dist) {
        if (mask) { 
            lmt_memory_free(mask);
        }
        if (px_dist) {
            lmt_memory_free(px_dist);
        }
        return 0;
    }

    memset(mask, 0, n);

    for (int i = 1; i <= n_items; i++) {
        lua_rawgeti(L, 1, i);
        if (lua_type(L, -1) == LUA_TTABLE) {
            lua_getfield(L, -1, "bytemap");
            bytemap_data *bm = bytemaplib_valid(L, -1);
            lua_pop(L, 1);
            if (bm && bm->data && bm->nx > 0 && bm->ny > 0) {
                int x_px   = renderlib_clamp_to_int(lround(lua_opt_field_num(L, -1, "x_px", 0.0)));
                int ox     = x_px + shift_x;
                int s      = bm->nz > 0 ? bm->nz : 1;
                int copy_h = bm->ny < height ? bm->ny : height;
                for (int y = 0; y < copy_h; y++) {
                    size_t src_row = (size_t) y * (size_t) bm->nx * (size_t) s;
                    size_t dst_row = (size_t) y * (size_t) width;
                    for (int x = 0; x < bm->nx; x++) {
                        int dx = ox + x;
                        if (dx >= 0 && dx < width) {
                            if (bm->data[src_row + (size_t) x * (size_t) s] >= threshold_byte) {
                                mask[dst_row + (size_t) dx] = 1;
                            }
                        }
                    }
                }
            }
        }
        lua_pop(L, 1);
    }

    if (! chamfer_px_from_mask(mask, width, height, px_dist)) {
        lmt_memory_free(mask);
        lmt_memory_free(px_dist);
        return 0;
    }

    bytemap_data *out = alloc_bytemap_userdata(L, width, height, 1);
    if (! out) {
        lmt_memory_free(mask);
        lmt_memory_free(px_dist);
        return 0;
    }

    /* the origin (placement x = 0) is at column shift_x of the canvas */

    out->ox      = shift_x;
    out->oy      = out_oy;
    out->usage   = bytemap_usage_unset;
    out->scale   = out_scale;
    double inv_r = 1.0 / fmax(radius, 0.001);

    const render_heat_lut *heat_lut = render_heat_lut_shared();

    for (size_t i = 0; i < n; i++) {
        double heat = render_heat_lut_get(heat_lut, px_dist[i] * inv_r);
        int    b    = (int) lround(fmax(0.0, fmin(1.0, heat)) * 255.0);
        out->data[i] = valid_byte(b);
    }

    lmt_memory_free(mask);
    lmt_memory_free(px_dist);
    return 1;
}

typedef struct pair_sample {
    int x;
    int y;
    int shared;
} pair_sample;

/* the score of a kern is how far the mean coupling (as in render.scorepair) is from the target */

static double eval_kern_against_field(
    const double       *dist1,
    int                 cw,
    int                 ch,
    int                 canvas_min_x,
    const pair_sample  *samples,
    size_t              n_samples,
    size_t              n_shared,
    double              adv1,
    double              scale,
    double              origin_shift_px,
    double              kern,
    double              inv_r,
    double              target_coupling,
    int                 is_logo,
    double             *out_distance,
    double             *out_coupling)
{
    int dx2 = renderlib_clamp_to_int(floor(adv1 * scale + kern * scale + origin_shift_px + 0.5));

    double min_distance = INFINITY;
    double coupling_sum = 0.0;
    double shared_sum   = 0.0;

    for (size_t i = 0; i < n_samples; i++) {
        const pair_sample *s  = &samples[i];
        int                cx = dx2 + s->x - canvas_min_x;
        int                cy = s->y;
        if (cx >= 0 && cx < cw && cy >= 0 && cy < ch) {
            double d = dist1[(size_t) cy * (size_t) cw + (size_t) cx];
            double c = 1.0 / (1.0 + fmax(0.0, d) * inv_r);
            if (d < min_distance) {
                min_distance = d;
            }
            coupling_sum += c;
            if (s->shared) {
                shared_sum += c;
            }
        }
    }

    double avg_coupling = (n_shared  > 0) ? (shared_sum   / (double) n_shared)
                        : (n_samples > 0) ? (coupling_sum / (double) n_samples) : 0.0;

    if (out_distance) { *out_distance = min_distance; }
    if (out_coupling) { *out_coupling = avg_coupling; }

    return is_logo ? fmax(0.0, target_coupling - avg_coupling) : fabs(avg_coupling - target_coupling);
}

/*
    render.scankern(bm1, bm2, options) -> kern, score, info_table

    searches the kern (in font units) between `kern_min` and `kern_max` where the coupling
    of the pair (as in render.scorepair, so in the rows where `bm1` has ink) is closest to
    `target_coupling`, first in steps of `coarse_step` and then
    in steps of `kern_step` around the best one; only kerns that keep the edge of `bm2` at
    least `min_gap` (in font units) away from the ink of `bm1` count, and when there are
    none, not even at `kern_max`, the result is `kern_max`; the info table has
    `avg_coupling`, `active_rows` and `distance` (in pixels) at that kern
*/

static int renderlib_scankern(lua_State *L)
{
    bytemap_data *bm1 = bytemaplib_valid(L, 1);
    bytemap_data *bm2 = bytemaplib_valid(L, 2);

    if (! bm1 || ! bm2 || ! bm1->data || ! bm2->data || bm1->nx < 1 || bm1->ny < 1 || bm2->nx < 1 || bm2->ny < 1) {
        return 0;
    }

    int    options_idx = (lua_type(L, 3) == LUA_TTABLE) ? 3 : 0;
    int    h1          = bm1->ny;
    int    h2          = bm2->ny;
    int    h_ref       = h1 > h2 ? h1 : h2;
    double scale       = lua_opt_field_num(L, options_idx, "scale", (bm1->scale > 0.0 && isfinite(bm1->scale)) ? bm1->scale : 1.0);

    if (scale <= 0.0 || !isfinite(scale)) {
        scale = 1.0;
    }

    double adv1             = lua_opt_field_num(L, options_idx, "advance1",           (bm1->advance > 0.0 && isfinite(bm1->advance)) ? bm1->advance : ((double) bm1->nx / scale));
    double ink_threshold    = lua_opt_field_num(L, options_idx, "ink_threshold",      0.25);
    double radius_px        = lua_opt_field_num(L, options_idx, "coupling_radius_px", fmax(6.0, (double) h_ref * 0.14));
    double min_gap          = lua_opt_field_num(L, options_idx, "min_gap",            0.0);
    double target_coupling  = lua_opt_field_num(L, options_idx, "target_coupling",    0.45);
    double origin_shift_px  = lua_opt_field_num(L, options_idx, "origin_shift_px",    0.0);
    double k_min            = lua_opt_field_num(L, options_idx, "kern_min",           -250.0);
    double k_max            = lua_opt_field_num(L, options_idx, "kern_max",           50.0);
    double coarse_step      = lua_opt_field_num(L, options_idx, "coarse_step",        20.0);
    double fine_step        = lua_opt_field_num(L, options_idx, "kern_step",          5.0);

    if (coarse_step <= 0.0) { coarse_step = 20.0; }
    if (fine_step   <= 0.0) { fine_step   = 5.0;  }

    if (k_max < k_min) {
        double tmp = k_min;
        k_min = k_max;
        k_max = tmp;
    }
    if (k_min < -1e6) { k_min = -1e6; }
    if (k_max >  1e6) { k_max =  1e6; }

    int    has_edge_depth = 0;
    double edge_depth_px  = 0.0;
    int    is_logo        = 0;

    if (options_idx) {
        lua_getfield(L, options_idx, "edge_depth_px");
        if (lua_type(L, -1) == LUA_TNUMBER && isfinite(lua_tonumber(L, -1))) {
            has_edge_depth = 1;
            edge_depth_px = lua_tonumber(L, -1);
        }
        lua_pop(L, 1);

        lua_getfield(L, options_idx, "logo");
        if (lua_type(L, -1) == LUA_TBOOLEAN && lua_toboolean(L, -1)) is_logo = 1;
        lua_pop(L, 1);
    }

    unsigned char threshold_byte = (unsigned char) lround(fmax(0.0, fmin(1.0, ink_threshold)) * 255.0);

    int w1           = bm1->nx;
    int w2           = bm2->nx;
    int min_dx2      = (int) floor((adv1 + fmin(k_min, 0.0)) * scale + origin_shift_px) - 2;
    int max_dx2      = (int) ceil ((adv1 + fmax(k_max, 0.0)) * scale + origin_shift_px) + w2 + 2;
    int canvas_min_x = min_dx2 < 0 ? min_dx2 : 0;
    int canvas_max_x = w1 > max_dx2 ? w1 : max_dx2;
    int cw           = canvas_max_x - canvas_min_x;
    int ch           = h_ref < 1 ? 1 : h_ref;

    if (cw < 1) {
        cw = 1;
    }

    size_t         cn          = (size_t) cw * (size_t) ch;
    unsigned char *mask1       = lmt_memory_malloc(cn);
    double        *dist1       = lmt_memory_malloc(cn * sizeof(double));
    size_t         max_samples = (size_t) w2 * (size_t) h2;
    pair_sample   *samples     = max_samples > 0 ? lmt_memory_malloc(max_samples * sizeof(pair_sample)) : NULL;

    if (! mask1 || ! dist1 || (max_samples > 0 && !samples)) {
        if (mask1) { 
            lmt_memory_free(mask1);
        }
        if (dist1) {
            lmt_memory_free(dist1);
        }
        if (samples) {
            lmt_memory_free(samples);
        }
        return 0;
    }

    memset(mask1, 0, cn);

    int ox1 = -canvas_min_x;
    int s1  = bm1->nz > 0 ? bm1->nz : 1;

    for (int y = 0; y < h1 && y < ch; y++) {
        size_t src_row = (size_t) y * (size_t) w1 * (size_t) s1;
        size_t dst_row = (size_t) y * (size_t) cw;
        for (int x = 0; x < w1; x++) {
            int dx = ox1 + x;
            if (dx >= 0 && dx < cw && bm1->data[src_row + (size_t) x * (size_t) s1] >= threshold_byte) {
                mask1[dst_row + (size_t) dx] = 1;
            }
        }
    }

    if (! chamfer_px_from_mask(mask1, cw, ch, dist1)) {
        lmt_memory_free(mask1);
        lmt_memory_free(dist1);
        if (samples) lmt_memory_free(samples);
        return 0;
    }
    lmt_memory_free(mask1);

    /* the rows of bm1 with ink, precomputed once instead of scanned per row of bm2 */

    unsigned char *ink1 = lmt_memory_malloc((size_t) h1);
    if (! ink1) {
        lmt_memory_free(dist1);
        if (samples) lmt_memory_free(samples);
        return 0;
    }
    for (int y = 0; y < h1; y++) {
        ink1[y] = (unsigned char) bytemap_row_has_ink(bm1, y, threshold_byte);
    }

    int    s2          = bm2->nz > 0 ? bm2->nz : 1;
    size_t n_samples   = 0;
    size_t n_shared    = 0;
    int    active_rows = 0;

    for (int y = 0; y < h2; y++) {
        size_t r2 = (size_t) y * (size_t) w2 * (size_t) s2;
        size_t n0 = n_samples;
        int first_x = -1;
        if (has_edge_depth) {
            for (int x = 0; x < w2; x++) {
                if (bm2->data[r2 + (size_t) x * (size_t) s2] >= threshold_byte) {
                    first_x = x;
                    break;
                }
            }
            if (first_x < 0) continue;
        }
        int max_x_in_row = has_edge_depth
            ? (int) fmin((double) (w2 - 1), floor((double) first_x + edge_depth_px))
            : (w2 - 1);
        int shared = (y < h1) ? ink1[y] : 0;

        for (int x = 0; x <= max_x_in_row; x++) {
            if (bm2->data[r2 + (size_t) x * (size_t) s2] >= threshold_byte) {
                samples[n_samples++] = (pair_sample) {
                    .x      = x,
                    .y      = y,
                    .shared = shared,
                };
                if (shared) {
                    n_shared++;
                }
            }
        }
        if (n_samples > n0) {
            active_rows++;
        }
    }

    double inv_r      = 1.0 / fmax(radius_px, 0.001);
    double gap_px     = fmax(min_gap, 0.0) * scale;
    int    has_seed   = 0;
    int    has_best   = 0;
    double seed_k     = k_max;
    double best_k     = k_max;
    double best_score = INFINITY;
    double best_dist  = 0.0;
    double best_coup  = 0.0;

    /* Coarse pass: only kerns where the inks stay apart (no overlap, at least the gap) */
    int coarse_count = 0;
    for (double k = k_min; n_samples > 0 && k <= k_max + 1e-9 && coarse_count < 100000; k += coarse_step) {
        coarse_count++;
        double dist = 0.0;
        double coup = 0.0;
        double sc   = eval_kern_against_field(
            dist1, cw, ch, canvas_min_x, samples, n_samples, n_shared, adv1, scale, origin_shift_px, k,
            inv_r, target_coupling, is_logo, &dist, &coup
        );
        if (dist > 0.0 && dist >= gap_px && sc < best_score) {
            best_score = sc;
            seed_k     = k;
            has_seed   = 1;
        }
    }

    if (has_seed) {
        double fine_from = fmax(k_min, seed_k - coarse_step);
        double fine_to   = fmin(k_max, seed_k + coarse_step);
        best_score = INFINITY;
        int fine_count = 0;
        for (double k = fine_from; k <= fine_to + 1e-9 && fine_count < 100000; k += fine_step) {
            fine_count++;
            double dist = 0.0;
            double coup = 0.0;
            double sc   = eval_kern_against_field(
                dist1, cw, ch, canvas_min_x, samples, n_samples, n_shared, adv1, scale, origin_shift_px, k,
                inv_r, target_coupling, is_logo, &dist, &coup
            );
            if (dist > 0.0 && dist >= gap_px && sc < best_score) {
                best_score = sc;
                best_k     = k;
                best_dist  = dist;
                best_coup  = coup;
                has_best   = 1;
            }
        }
    }

    if (! has_best) {
        /* nothing keeps the gap, so the pair stays at kern_max */
        best_k     = k_max;
        best_score = eval_kern_against_field(
            dist1, cw, ch, canvas_min_x, samples, n_samples, n_shared, adv1, scale, origin_shift_px, k_max,
            inv_r, target_coupling, is_logo, &best_dist, &best_coup
        );
    }

    lmt_memory_free(dist1);
    lmt_memory_free(ink1);
    if (samples) {
        lmt_memory_free(samples);
    }

    lua_pushnumber(L, best_k);
    lua_pushnumber(L, best_score);
    lua_createtable(L, 0, 3);
    lua_pushnumber(L, best_coup);
    lua_setfield(L, -2, "avg_coupling");
    lua_pushinteger(L, active_rows);
    lua_setfield(L, -2, "active_rows");
    lua_pushnumber(L, best_dist);
    lua_setfield(L, -2, "distance");
    return 3;
}

/*tex

Practical Default Baseline for \type{render.protrusion(bm, options)}:

\startitemize

\startitem
    \type{ink_threshold = 0.25}: Pixel coverage threshold (in \type{[0.0, 1.0]}, mapped to
    \type{0..255}) separating inked edges from subpixel anti-aliasing fringes. Requires
    \type{invert = true} when rasterizing glyphs so ink corresponds to high byte values.
\stopitem

\startitem
    \type{flip_y = true}: Respects vertical row orientation (passed as an option rather
    than stored on the bytemap).
\stopitem

\startitem
    \type{xheight = 0}, \type{left_reach = 0}, \type{right_reach = 0}, \type{left_blank = 0}
    and \type{right_blank = 0}: When \type{xheight} is set (in font units, for a bitmap
    rendered with \type{max_height} and \type{max_depth} so that all glyphs share a scale),
    \type{left_white} and \type{right_white} report the mean white between the edges of the
    advance box and the ink, per row from the baseline up to the x-height, in font units. A
    row without ink is white over the full width, but at most the blank of that side when
    set, so that a wide glyph with little ink, like a dash, does not count its width. In a
    row with ink at most the reach of that side counts when set, so that ink that is near
    defines the edge. Without \type{xheight} both are zero.
\stopitem

\startitem
    \type{top = false} and \type{bottom = false}: With \type{xheight} set, the band also
    takes the rows above the x-height (below the baseline) as long as they have ink, for a
    glyph that has ink in the lowest (highest) quarter of the band: the rest of a capital or
    an ascender (a descender), but not an accent or the dot of an i, and not a quote (a
    comma).
\stopitem

\startitem
    \type{rows = false}: With \type{xheight} set, also return the rows of that band as
    \type{rows}, each with \type{y} (the middle of the row above the baseline), \type{left}
    and \type{right} (the white as counted), in font units, for visualizing.
\stopitem

\stopitemize

*/

/* The baseline is at row oy and the origin at column ox, so this is in font units. */

static inline double protrusion_row_u(bytemap_data *bm, int y, int flip_y)
{
    return (flip_y ? ((double) bm->oy - y - 0.5) : (y + 0.5 - (double) bm->oy)) / bm->scale;
}

/*tex

The per-row ink scan and the band that \type{render.protrusion} measures and
\type{render.corners} reduces, shared by both: for every row the leftmost and
rightmost inked pixel (two-ended scan, so side bearings cost nothing), and the
band in font units: from the baseline up to the x-height, extended upwards
(downwards) as long as there is ink when \type{top} (\type{bottom}) is set and
the glyph has ink in the lowest (highest) quarter of the band.

*/

typedef struct protrusion_scan {
    int   *row_left;   /* per active row: leftmost inked pixel            */
    int   *row_right;  /* per active row: rightmost inked pixel           */
    int   *row_index;  /* per bitmap row: index into row_left/right, -1   */
    int    active_rows;
    int    ny;
    int    flip_y;
    double u_top;
    double u_bottom;
} protrusion_scan;

static int protrusion_scan_rows(lua_State *L, bytemap_data *bm, int options_idx, protrusion_scan *scan)
{
    double ink_threshold = lua_opt_field_num(L, options_idx, "ink_threshold", 0.25);
    double xheight       = lua_opt_field_num(L, options_idx, "xheight",       0.0);

    int flip_y = 1;
    int top    = 0;
    int bottom = 0;
    if (options_idx) {
        lua_getfield(L, options_idx, "flip_y");
        if (lua_type(L, -1) == LUA_TBOOLEAN) {
            flip_y = lua_toboolean(L, -1);
        } else if (lua_type(L, -1) == LUA_TNUMBER) {
            flip_y = lmt_tointeger(L, -1) != 0;
        }
        lua_pop(L, 1);
        lua_getfield(L, options_idx, "top");
        top = lua_toboolean(L, -1);
        lua_pop(L, 1);
        lua_getfield(L, options_idx, "bottom");
        bottom = lua_toboolean(L, -1);
        lua_pop(L, 1);
    }

    if (ink_threshold < 0.0) { ink_threshold = 0.0; }
    if (ink_threshold > 1.0) { ink_threshold = 1.0; }
    if (xheight       < 0.0) { xheight       = 0.0; }

    scan->row_left    = NULL;
    scan->row_right   = NULL;
    scan->row_index   = NULL;
    scan->active_rows = 0;
    scan->ny          = bm->ny;
    scan->flip_y      = flip_y;
    scan->u_top       = xheight;
    scan->u_bottom    = 0.0;

    int threshold_byte = (int) lround(ink_threshold * 255.0);
    int nx             = bm->nx;
    int ny             = bm->ny;
    int nz             = bm->nz;

    scan->row_left  = lmt_memory_malloc((size_t) ny * sizeof(int));
    scan->row_right = lmt_memory_malloc((size_t) ny * sizeof(int));
    scan->row_index = lmt_memory_malloc((size_t) ny * sizeof(int));

    if (! scan->row_left || ! scan->row_right || ! scan->row_index) {
        return 0;
    }

    int active_rows = 0;

    for (int y = 0; y < ny; y++) {
        int l_x = -1;
        int r_x = -1;
        const unsigned char *row_ptr = bm->data + ((size_t) y * (size_t) nx * (size_t) nz);

        /* two-ended scan: read the side bearings instead of every pixel; a run
           over thousands of glyphs makes the difference noticeable */

        for (int x = 0; x < nx; x++) {
            if (bytemap_pixel_byte(bm, row_ptr + (size_t) x * (size_t) nz) >= threshold_byte) {
                l_x = x;
                break;
            }
        }
        if (l_x >= 0) {
            for (int x = nx - 1; x > l_x; x--) {
                if (bytemap_pixel_byte(bm, row_ptr + (size_t) x * (size_t) nz) >= threshold_byte) {
                    r_x = x;
                    break;
                }
            }
            if (r_x < 0) {
                r_x = l_x; /* a single inked pixel in the row */
            }
        }

        if (l_x >= 0 && r_x >= l_x) {
            scan->row_left[active_rows]  = l_x;
            scan->row_right[active_rows] = r_x;
            scan->row_index[y]           = active_rows;
            active_rows++;
        } else {
            scan->row_index[y] = -1;
        }
    }

    scan->active_rows = active_rows;

    if (xheight > 0.0 && bm->scale > 0.0) {
        double u_top    = xheight;
        double u_bottom = 0.0;
        if (top || bottom) {
            int near_baseline = 0;
            int near_xheight  = 0;
            for (int y = 0; y < ny; y++) {
                if (scan->row_index[y] >= 0) {
                    double u = protrusion_row_u(bm, y, flip_y);
                    if (u >= 0.0 && u <= 0.25 * xheight) {
                        near_baseline = 1;
                    } else if (u >= 0.75 * xheight && u <= xheight) {
                        near_xheight = 1;
                    }
                }
            }
            if (top && near_baseline) {
                /* upward from the x-height */
                for (int k = 0; k < ny; k++) {
                    int    y = flip_y ? ny - 1 - k : k;
                    double u = protrusion_row_u(bm, y, flip_y);
                    if (u > xheight) {
                        if (scan->row_index[y] < 0) {
                            break;
                        } else {
                            u_top = u;
                        }
                    }
                }
            }
            if (bottom && near_xheight) {
                /* downward from the baseline */
                for (int k = 0; k < ny; k++) {
                    int    y = flip_y ? k : ny - 1 - k;
                    double u = protrusion_row_u(bm, y, flip_y);
                    if (u < 0.0) {
                        if (scan->row_index[y] < 0) {
                            break;
                        } else {
                            u_bottom = u;
                        }
                    }
                }
            }
        }
        scan->u_top    = u_top;
        scan->u_bottom = u_bottom;
    }

    return 1;
}

static void protrusion_scan_free(protrusion_scan *scan)
{
    if (scan->row_left)  { lmt_memory_free(scan->row_left);  }
    if (scan->row_right) { lmt_memory_free(scan->row_right); }
    if (scan->row_index) { lmt_memory_free(scan->row_index); }
}

static int renderlib_protrusion(lua_State *L)
{
    bytemap_data *bm = bytemaplib_valid(L, 1);
    if (! bm || ! bm->data || ! bytemap_okay(bm->nx, bm->ny, bm->nz)) {
        lua_createtable(L, 0, 3);
        lua_pushinteger(L, 0);   lua_setfield(L, -2, "active_rows");
        lua_pushnumber (L, 0.0); lua_setfield(L, -2, "left_white");
        lua_pushnumber (L, 0.0); lua_setfield(L, -2, "right_white");
        return 1;
    }

    int    options_idx   = (lua_type(L, 2) == LUA_TTABLE) ? 2 : 0;
    double xheight       = lua_opt_field_num(L, options_idx, "xheight",       0.0);
    double left_reach    = lua_opt_field_num(L, options_idx, "left_reach",    0.0);
    double right_reach   = lua_opt_field_num(L, options_idx, "right_reach",   0.0);
    double left_blank    = lua_opt_field_num(L, options_idx, "left_blank",    0.0);
    double right_blank   = lua_opt_field_num(L, options_idx, "right_blank",   0.0);

    if (left_reach  < 0.0) { left_reach  = 0.0; }
    if (right_reach < 0.0) { right_reach = 0.0; }
    if (left_blank  < 0.0) { left_blank  = 0.0; }
    if (right_blank < 0.0) { right_blank = 0.0; }

    int rows = 0;
    if (options_idx) {
        lua_getfield(L, options_idx, "rows");
        rows = lua_toboolean(L, -1);
        lua_pop(L, 1);
    }

    protrusion_scan scan;

    if (! protrusion_scan_rows(L, bm, options_idx, &scan)) {
        return luaL_error(L, "out of memory in render.protrusion");
    }

    int    active_rows = scan.active_rows;
    int    band_rows   = 0;
    double left_white  = 0.0;
    double right_white = 0.0;
    int    rows_idx    = 0;

    if (rows && xheight > 0.0) {
        /* this table stays on the stack until the result is made */
        lua_newtable(L);
        rows_idx = lua_gettop(L);
    }

    for (int y = 0; y < scan.ny; y++) {
        double u = protrusion_row_u(bm, y, scan.flip_y);
        if (u >= scan.u_bottom && u <= scan.u_top) {
            double w_l = bm->advance;
            double w_r = bm->advance;
            int    i   = scan.row_index[y];
            if (i >= 0) {
                w_l = ((double) (scan.row_left[i] - bm->ox)) / bm->scale;
                w_r = bm->advance - ((double) (scan.row_right[i] + 1 - bm->ox)) / bm->scale;
                if (left_reach  > 0.0 && w_l > left_reach ) { w_l = left_reach;  }
                if (right_reach > 0.0 && w_r > right_reach) { w_r = right_reach; }
            } else {
                if (left_blank  > 0.0 && w_l > left_blank ) { w_l = left_blank;  }
                if (right_blank > 0.0 && w_r > right_blank) { w_r = right_blank; }
            }
            left_white  += w_l;
            right_white += w_r;
            band_rows++;
            if (rows_idx) {
                lua_createtable(L, 0, 3);
                lua_pushnumber(L, u);   lua_setfield(L, -2, "y");
                lua_pushnumber(L, w_l); lua_setfield(L, -2, "left");
                lua_pushnumber(L, w_r); lua_setfield(L, -2, "right");
                lua_rawseti(L, rows_idx, band_rows);
            }
        }
    }

    if (band_rows > 0) {
        left_white  /= band_rows;
        right_white /= band_rows;
    }

    protrusion_scan_free(&scan);

    lua_createtable(L, 0, 4);
    lua_pushinteger(L, active_rows); lua_setfield(L, -2, "active_rows");
    lua_pushnumber (L, left_white);  lua_setfield(L, -2, "left_white");
    lua_pushnumber (L, right_white); lua_setfield(L, -2, "right_white");
    if (rows_idx) {
        lua_pushvalue(L, rows_idx);
        lua_setfield(L, -2, "rows");
    }
    return 1;
}

/*tex

The corner kerns of math in one go, \type{render.corners(bm, box, bands, options)}: the
rows of the protrusion band placed in the box the backend draws the glyph in, and the
least white between that ink and the edges of the box per corner, over the rows of the
band of that corner, and per side over all rows. It is the combination of what the font
mechanism does in Lua (\type{render.protrusion} with \type{rows}, then \type{place} and
\type{whites} in \type{font-ren.lmt}), without the intermediate tables.

\startitemize

\startitem
    \type{box}: \type{width} (the width of the box, in font units; the whites are measured
    to its edges), \type{xoffset}, \type{yoffset}, \type{units} (1 for a glyph of the font
    itself, else the factor between the units of the two fonts), \type{scale},
    \type{extend}, \type{squeeze} and \type{slant}, as in the placement: x = scale *
    extend * (xoffset + units * x) + scale * squeeze * slant * units * y and y = scale *
    squeeze * (yoffset + units * y). The default for everything but \type{width} is
    \type{1}, for \type{slant} and the offsets \type{0}.
\stopitem

\startitem
    \type{bands}: \type{tl}, \type{tr}, \type{bl} and \type{br}, each the lowest and
    highest placed y of the band of that corner, so \type{\{lo, hi\}}; a corner without a
    band gets no white.
\stopitem

\startitem
    \type{options}: the band options of \type{render.protrusion} (\type{xheight},
    \type{top}, \type{bottom}, \type{ink_threshold}, \type{flip_y}); with \type{rows} set,
    the placed rows come as second return value, each \type{\{y, left, right\}}, with the
    placement of the middle of the row and of the left and right ink edge.
\stopitem

\stopitemize

The result is the whites \type{tl}, \type{tr}, \type{bl}, \type{br}, \type{left} and
\type{right}, in the units of the box; a white that no row falls in is absent, and so is
one of the sides of a glyph without ink in the band.

*/

static int renderlib_corners(lua_State *L)
{
    bytemap_data *bm = bytemaplib_valid(L, 1);
    if (! bm || ! bm->data || ! bytemap_okay(bm->nx, bm->ny, bm->nz)) {
        lua_newtable(L);
        return 1;
    }

    int box_idx   = (lua_type(L, 2) == LUA_TTABLE) ? 2 : 0;
    int bands_idx = (lua_type(L, 3) == LUA_TTABLE) ? 3 : 0;
    int opt_idx   = (lua_type(L, 4) == LUA_TTABLE) ? 4 : 0;

    double width    = lua_opt_field_num(L, box_idx, "width",   0.0);
    double xoffset  = lua_opt_field_num(L, box_idx, "xoffset", 0.0);
    double yoffset  = lua_opt_field_num(L, box_idx, "yoffset", 0.0);
    double units    = lua_opt_field_num(L, box_idx, "units",   1.0);
    double scale    = lua_opt_field_num(L, box_idx, "scale",   1.0);
    double extend   = scale * lua_opt_field_num(L, box_idx, "extend",  1.0);
    double squeeze  = scale * lua_opt_field_num(L, box_idx, "squeeze", 1.0);
    double slant    = squeeze * lua_opt_field_num(L, box_idx, "slant", 0.0);

    double tl_lo = -HUGE_VAL, tl_hi = HUGE_VAL;
    double tr_lo = -HUGE_VAL, tr_hi = HUGE_VAL;
    double bl_lo = -HUGE_VAL, bl_hi = HUGE_VAL;
    double br_lo = -HUGE_VAL, br_hi = HUGE_VAL;

    if (bands_idx) {
        static const char *names[] = { "tl", "tr", "bl", "br" };
        double *los[] = { &tl_lo, &tr_lo, &bl_lo, &br_lo };
        double *his[] = { &tl_hi, &tr_hi, &bl_hi, &br_hi };
        for (int i = 0; i < 4; i++) {
            lua_getfield(L, bands_idx, names[i]);
            if (lua_type(L, -1) == LUA_TTABLE && lua_rawlen(L, -1) >= 2) {
                *los[i] = lua_table_num(L, -1, 1, *los[i]);
                *his[i] = lua_table_num(L, -1, 2, *his[i]);
            }
            lua_pop(L, 1);
        }
    }

    int want_rows = 0;
    if (opt_idx) {
        lua_getfield(L, opt_idx, "rows");
        want_rows = lua_toboolean(L, -1);
        lua_pop(L, 1);
    }

    protrusion_scan scan;

    if (! protrusion_scan_rows(L, bm, opt_idx, &scan)) {
        return luaL_error(L, "out of memory in render.corners");
    }

    if (want_rows) {
        lua_newtable(L); /* placed rows, returned after the whites */
    }
    int rows_idx = want_rows ? lua_gettop(L) : 0;

    lua_newtable(L);
    int whites_idx = lua_gettop(L);

    int    n_rows   = 0;
    int    have_tl  = 0, have_tr = 0, have_bl = 0, have_br = 0;
    int    have_left = 0, have_right = 0;
    double tl = 0.0, tr = 0.0, bl = 0.0, br = 0.0, left = 0.0, right = 0.0;

    if (scan.u_top > 0.0 && bm->scale > 0.0) {
        for (int y = 0; y < scan.ny; y++) {
            double u = protrusion_row_u(bm, y, scan.flip_y);
            if (u >= scan.u_bottom && u <= scan.u_top) {
                int i = scan.row_index[y];
                if (i >= 0) {
                    double w_l = ((double) (scan.row_left[i] - bm->ox)) / bm->scale;
                    if (w_l < bm->advance) {
                        double w_r = bm->advance - ((double) (scan.row_right[i] + 1 - bm->ox)) / bm->scale;
                        double y_u = units * u;
                        double dx  = slant * y_u;
                        double py  = squeeze * (yoffset + y_u);
                        double pl  = extend * (xoffset + units * w_l) + dx;
                        double pr  = extend * (xoffset + units * (bm->advance - w_r)) + dx;
                        double wl  = pl;
                        double wr  = width - pr;
                        n_rows++;
                        if (py >= tl_lo && py <= tl_hi && (! have_tl || wl < tl)) { tl = wl; have_tl = 1; }
                        if (py >= tr_lo && py <= tr_hi && (! have_tr || wr < tr)) { tr = wr; have_tr = 1; }
                        if (py >= bl_lo && py <= bl_hi && (! have_bl || wl < bl)) { bl = wl; have_bl = 1; }
                        if (py >= br_lo && py <= br_hi && (! have_br || wr < br)) { br = wr; have_br = 1; }
                        if (! have_left  || wl < left)  { left  = wl; have_left  = 1; }
                        if (! have_right || wr < right) { right = wr; have_right = 1; }
                        if (rows_idx) {
                            lua_createtable(L, 3, 0);
                            lua_pushnumber(L, py);
                            lua_rawseti(L, -2, 1);
                            lua_pushnumber(L, pl);
                            lua_rawseti(L, -2, 2);
                            lua_pushnumber(L, pr);
                            lua_rawseti(L, -2, 3);
                            lua_rawseti(L, rows_idx, n_rows);
                        }
                    }
                }
            }
        }
    }

    protrusion_scan_free(&scan);

    if (have_left) {
        if (have_tl) { lua_pushnumber(L, tl); lua_setfield(L, whites_idx, "tl"); }
        if (have_tr) { lua_pushnumber(L, tr); lua_setfield(L, whites_idx, "tr"); }
        if (have_bl) { lua_pushnumber(L, bl); lua_setfield(L, whites_idx, "bl"); }
        if (have_br) { lua_pushnumber(L, br); lua_setfield(L, whites_idx, "br"); }
        lua_pushnumber(L, left);  lua_setfield(L, whites_idx, "left");
        lua_pushnumber(L, right); lua_setfield(L, whites_idx, "right");
    }

    if (rows_idx) {
        lua_pushvalue(L, whites_idx);
        lua_pushvalue(L, rows_idx);
        return 2;
    } else {
        lua_pushvalue(L, whites_idx);
        return 1;
    }
}

/*tex

The inner white of a glyph for its expansion and compression, \type{render.expansion(bm, options)}:

\startitemize

\startitem
    \type{ink_threshold = 0.25}: Pixel coverage threshold (in \type{[0.0, 1.0]}, mapped to
    \type{0..255}) separating inked pixels from background/anti-aliasing fringe. Requires
    \type{invert = true} during glyph rasterization so ink corresponds to high values.
\stopitem

\startitem
    \type{xheight = 0}: When set (in font units, for a bitmap rendered with \type{max_height}
    and \type{max_depth} so that all glyphs share a scale), \type{gap} reports the narrowest
    inner white run per row in the middle half of the x-height band, averaged and in font
    units. Counters close up first when shrinking; zero means that there is no inner gap.
\stopitem

\startitem
    \type{runs = false}: When true (and with \type{xheight}), the result also has \type{runs}:
    for each row with an inner gap the narrowest white run, as \type{row}, \type{first} and
    \type{last} in pixels of the bytemap (zero based, row zero at the top when \type{flip_y}),
    so that one can show what \type{gap} measures.
\stopitem

\startitem
    \type{sliver = 0}: With \type{xheight}, a white run of at most this many pixels is a sliver,
    as where two strokes meet or where a fork begins, and not a gap. Such a run would otherwise be
    the gap of its row and pull the mean down, most when only a few rows have a gap.
\stopitem

\stopitemize

*/

static int renderlib_expansion(lua_State *L)
{
    bytemap_data *bm = bytemaplib_valid(L, 1);
    if (! bm || ! bm->data || ! bytemap_okay(bm->nx, bm->ny, bm->nz)) {
        lua_createtable(L, 0, 1);
        lua_pushnumber(L, 0.0); lua_setfield(L, -2, "gap");
        return 1;
    }

    int    options_idx   = (lua_type(L, 2) == LUA_TTABLE) ? 2 : 0;
    double ink_threshold = lua_opt_field_num(L, options_idx, "ink_threshold", 0.25);
    double xheight       = lua_opt_field_num(L, options_idx, "xheight",       0.0);
    double sliver        = lua_opt_field_num(L, options_idx, "sliver",        0.0);

    int flip_y = 1;
    int runs   = 0;
    if (options_idx) {
        lua_getfield(L, options_idx, "flip_y");
        if (lua_type(L, -1) == LUA_TBOOLEAN) {
            flip_y = lua_toboolean(L, -1);
        } else if (lua_type(L, -1) == LUA_TNUMBER) {
            flip_y = lmt_tointeger(L, -1) != 0;
        }
        lua_pop(L, 1);
        lua_getfield(L, options_idx, "runs");
        runs = lua_toboolean(L, -1);
        lua_pop(L, 1);
    }

    if (ink_threshold < 0.0) { ink_threshold = 0.0; }
    if (ink_threshold > 1.0) { ink_threshold = 1.0; }
    if (sliver        < 0.0) { sliver        = 0.0; }

    int       threshold_byte = (int) lround(ink_threshold * 255.0);
    int       nx             = bm->nx;
    int       ny             = bm->ny;
    int       nz             = bm->nz;
    long long gap_pixels     = 0;
    int       gap_rows       = 0;
    int       runs_idx       = 0;

    if (runs && xheight > 0.0) {
        /* this table stays on the stack until the result is made */
        lua_newtable(L);
        runs_idx = lua_gettop(L);
    }

    for (int y = 0; y < ny; y++) {
        int r_x     = -1;
        int row_gap = 0;
        int row_pos = 0;
        int in_band = 0;
        const unsigned char *row_ptr = bm->data + ((size_t) y * (size_t) nx * (size_t) nz);

        if (xheight > 0.0 && bm->scale > 0.0) {
            /* the baseline is at row oy, so this is the height of the row in font units */
            double u = (flip_y ? ((double) bm->oy - y - 0.5) : (y + 0.5 - (double) bm->oy)) / bm->scale;
            in_band = u >= 0.25 * xheight && u <= 0.75 * xheight;
        }

        for (int x = 0; x < nx; x++) {
            int v = bytemap_pixel_byte(bm, row_ptr + (size_t) x * (size_t) nz);
            if (v >= threshold_byte) {
                if (in_band && r_x >= 0 && x - r_x - 1 > sliver && (row_gap == 0 || x - r_x - 1 < row_gap)) {
                    row_gap = x - r_x - 1;
                    row_pos = r_x + 1;
                }
                r_x = x;
            }
        }

        if (row_gap > 0) {
            gap_pixels += row_gap;
            gap_rows++;
            if (runs_idx) {
                lua_createtable(L, 0, 3);
                lua_pushinteger(L, y);                     lua_setfield(L, -2, "row");
                lua_pushinteger(L, row_pos);               lua_setfield(L, -2, "first");
                lua_pushinteger(L, row_pos + row_gap - 1); lua_setfield(L, -2, "last");
                lua_rawseti(L, runs_idx, gap_rows);
            }
        }
    }

    double gap = (gap_rows > 0) ? ((double) gap_pixels / (double) gap_rows / bm->scale) : 0.0;

    lua_createtable(L, 0, 2);
    lua_pushnumber(L, gap); lua_setfield(L, -2, "gap");
    if (runs_idx) {
        lua_pushvalue(L, runs_idx);
        lua_setfield(L, -2, "runs");
    }
    return 1;
}

/*tex

    When we started doing large scale experiments with expansion and protrusion we switched to 
    Mikaels machine where we had access to the Claude workbench. We needed to test with many 
    fonts in a standard \CONTEXT\ distribution that of cource included source. The next helper 
    was the result of that and the expansion and protrusion helpers got a few extras too. 

    We started from looking at overlays of original, expanded and compressed glyphs, possible 
    artifacts, curvature, horizontal versus vertical strokes and so on. This resulted on a 
    more precise look at the curves: a pretty clever contribution!  

*/

/*tex

Shape properties for \type{render.outline(glyph, options)}, taken from the outline itself and not
from a bitmap: the share of the outline length that is curved and the share that runs nearly
horizontal. Round shapes show stretching most, while in a mostly horizontal shape (a dash) it
hardly shows. Open subpaths are closed as when rendering.

\startitemize

\startitem
    \type{curve_threshold = 0.08}: A cubic counts as curved when one of its control points is
    further from the chord than this fraction of the chord length. Some fonts draw straight
    strokes as cubics.
\stopitem

\startitem
    \type{horizontal_slope = 0.268}: A piece counts as horizontal when its rise is at most this
    fraction of its run (15 degrees).
\stopitem

\startitem
    \type{steps = 12}: Cubics are flattened in this many pieces, as in \type{render.glyph}.
\stopitem

\startitem
    \type{pieces = false}: When true, the result also has \type{pieces}: the flattened outline
    as pieces with \type{x0}, \type{y0}, \type{x1} and \type{y1} in font units and the booleans
    \type{curved} and \type{horizontal}, so that one can show what is counted.
\stopitem

\stopitemize

*/

typedef struct outline_shares {
    double     total;
    double     curved;
    double     horizontal;
    double     slope;
    lua_State *L;
    int        pieces; /* stack index of the table with pieces, or zero */
    int        count;
} outline_shares;

static void outline_add_piece(outline_shares *s, double x0, double y0, double x1, double y1, int curved)
{
    double dx         = x1 - x0;
    double dy         = y1 - y0;
    double length     = sqrt(dx * dx + dy * dy);
    int    horizontal = fabs(dy) <= s->slope * fabs(dx);
    s->total += length;
    if (curved) {
        s->curved += length;
    }
    if (horizontal) {
        s->horizontal += length;
    }
    if (s->pieces && length > 0.0) {
        lua_State *L = s->L;
        lua_createtable(L, 0, 6);
        lua_pushnumber (L, x0);         lua_setfield(L, -2, "x0");
        lua_pushnumber (L, y0);         lua_setfield(L, -2, "y0");
        lua_pushnumber (L, x1);         lua_setfield(L, -2, "x1");
        lua_pushnumber (L, y1);         lua_setfield(L, -2, "y1");
        lua_pushboolean(L, curved);     lua_setfield(L, -2, "curved");
        lua_pushboolean(L, horizontal); lua_setfield(L, -2, "horizontal");
        lua_rawseti(L, s->pieces, ++s->count);
    }
}

static int renderlib_outline(lua_State *L)
{
    if (lua_type(L, 1) != LUA_TTABLE) {
        return 0;
    }

    int    options_idx = (lua_type(L, 2) == LUA_TTABLE) ? 2 : 0;
    double threshold   = lua_opt_field_num(L, options_idx, "curve_threshold",  0.08);
    double slope       = lua_opt_field_num(L, options_idx, "horizontal_slope", 0.268);
    int    steps       = (int) lua_opt_field_num(L, options_idx, "steps",      12);
    int    pieces      = 0;

    if (threshold < 0.0) { threshold = 0.0; }
    if (slope     < 0.0) { slope     = 0.0; }
    if (steps     < 1  ) { steps     = 1;   }

    if (options_idx) {
        lua_getfield(L, options_idx, "pieces");
        pieces = lua_toboolean(L, -1);
        lua_pop(L, 1);
    }

    if (pieces) {
        /* this table stays on the stack until the result is made */
        lua_newtable(L);
        pieces = lua_gettop(L);
    }

    outline_shares shares = {
        .total      = 0.0,
        .curved     = 0.0,
        .horizontal = 0.0,
        .slope      = slope,
        .L          = L,
        .pieces     = pieces,
        .count      = 0,
    };

    double cur_x       = 0.0;
    double cur_y       = 0.0;
    double start_x     = 0.0;
    double start_y     = 0.0;
    int    has_subpath = 0;

    lua_getfield(L, 1, "segments");
    if (lua_type(L, -1) == LUA_TTABLE) {
        int seg_idx = lua_gettop(L);
        int n_cmds  = (int) lua_rawlen(L, seg_idx);
        for (int i = 1; i <= n_cmds; i++) {
            lua_rawgeti(L, seg_idx, i);
            if (lua_type(L, -1) == LUA_TTABLE) {
                int cmd_idx = lua_gettop(L);
                int len     = (int) lua_rawlen(L, cmd_idx);
                if (len >= 1) {
                    lua_rawgeti(L, cmd_idx, len);
                    const char *op = (lua_type(L, -1) == LUA_TSTRING) ? lua_tostring(L, -1) : NULL;
                    if (op && strcmp(op, "m") == 0 && len >= 3) {
                        if (has_subpath) {
                            outline_add_piece(&shares, cur_x, cur_y, start_x, start_y, 0);
                        }
                        cur_x       = lua_table_num(L, cmd_idx, 1, 0.0);
                        cur_y       = lua_table_num(L, cmd_idx, 2, 0.0);
                        start_x     = cur_x;
                        start_y     = cur_y;
                        has_subpath = 1;
                    } else if (op && strcmp(op, "l") == 0 && len >= 3) {
                        if (! has_subpath) {
                            start_x     = cur_x;
                            start_y     = cur_y;
                            has_subpath = 1;
                        }
                        double nx = lua_table_num(L, cmd_idx, 1, 0.0);
                        double ny = lua_table_num(L, cmd_idx, 2, 0.0);
                        outline_add_piece(&shares, cur_x, cur_y, nx, ny, 0);
                        cur_x = nx;
                        cur_y = ny;
                    } else if (op && strcmp(op, "c") == 0 && len >= 7) {
                        if (! has_subpath) {
                            start_x     = cur_x;
                            start_y     = cur_y;
                            has_subpath = 1;
                        }
                        double x1 = lua_table_num(L, cmd_idx, 1, 0.0);
                        double y1 = lua_table_num(L, cmd_idx, 2, 0.0);
                        double x2 = lua_table_num(L, cmd_idx, 3, 0.0);
                        double y2 = lua_table_num(L, cmd_idx, 4, 0.0);
                        double ex = lua_table_num(L, cmd_idx, 5, 0.0);
                        double ey = lua_table_num(L, cmd_idx, 6, 0.0);
                        /* a cubic with its control points close to the chord is a straight stroke */
                        double cx     = ex - cur_x;
                        double cy     = ey - cur_y;
                        double chord  = cx * cx + cy * cy;
                        double d1     = fabs((x1 - cur_x) * cy - (y1 - cur_y) * cx);
                        double d2     = fabs((x2 - cur_x) * cy - (y2 - cur_y) * cx);
                        int    curved = chord > 0.0 && fmax(d1, d2) > threshold * chord;
                        double px     = cur_x;
                        double py     = cur_y;
                        for (int j = 1; j <= steps; j++) {
                            double nx, ny;
                            cubic_bezier_pt(cur_x, cur_y, x1, y1, x2, y2, ex, ey, (double) j / (double) steps, &nx, &ny);
                            outline_add_piece(&shares, px, py, nx, ny, curved);
                            px = nx;
                            py = ny;
                        }
                        cur_x = ex;
                        cur_y = ey;
                    } else if (op && strcmp(op, "close") == 0) {
                        if (has_subpath) {
                            outline_add_piece(&shares, cur_x, cur_y, start_x, start_y, 0);
                        }
                        cur_x       = start_x;
                        cur_y       = start_y;
                        has_subpath = 0;
                    }
                    lua_pop(L, 1); /* op */
                }
            }
            lua_pop(L, 1); /* cmd table */
        }
        if (has_subpath) {
            outline_add_piece(&shares, cur_x, cur_y, start_x, start_y, 0);
        }
    }
    lua_pop(L, 1); /* segments */

    lua_createtable(L, 0, 3);
    lua_pushnumber(L, shares.total > 0.0 ? shares.curved     / shares.total : 0.0); lua_setfield(L, -2, "curved");
    lua_pushnumber(L, shares.total > 0.0 ? shares.horizontal / shares.total : 0.0); lua_setfield(L, -2, "horizontal");
    if (pieces) {
        lua_pushvalue(L, pieces);
        lua_setfield(L, -2, "pieces");
    }
    return 1;
}

/*
    render.profile(bm, options) -> table

    the vertical profile of a glyph bytemap (as made by render.glyph, with the ink high): per
    slice of `step` font units (at least a column of pixels, which is the default) from the
    left of the bytemap, the height of the highest ink above the baseline and the depth of the
    lowest ink below it, in font units, so that the middle of an A has a negative depth; a
    slice without ink gets zero for both; a pixel is ink from `ink_threshold` on (any ink by
    default) and counts up to its edges, so that the profile is at most a pixel too large and
    never too small; the baseline is the row `oy` of the bytemap (rounded by render.glyph);
    the table has `first` (the left of the first slice, in font units from the origin),
    `step`, `heights` and `depths`; `flip_y` as for render.glyph
*/

static int renderlib_profile(lua_State *L)
{
    bytemap_data *bm = bytemaplib_valid(L, 1);
    if (! bm || ! bm->data || ! bytemap_okay(bm->nx, bm->ny, bm->nz) || ! (bm->scale > 0.0)) {
        return 0;
    }

    int    options_idx   = (lua_type(L, 2) == LUA_TTABLE) ? 2 : 0;
    double ink_threshold = lua_opt_field_num(L, options_idx, "ink_threshold", 0.0);
    double step          = lua_opt_field_num(L, options_idx, "step",          0.0);
    int    flip_y        = 1;

    if (options_idx) {
        lua_getfield(L, options_idx, "flip_y");
        if (lua_type(L, -1) == LUA_TBOOLEAN) {
            flip_y = lua_toboolean(L, -1);
        }
        lua_pop(L, 1);
    }

    double scale     = bm->scale;
    double columns   = fmax(step * scale, 1.0); /* pixels per slice */
    int    threshold = (int) lround(fmax(0.0, fmin(1.0, ink_threshold)) * 255.0);
    int    nx        = bm->nx;
    int    ny        = bm->ny;
    int    nz        = bm->nz;
    int    slices    = (int) floor(((double) nx - 0.5) / columns) + 1;
    double *heights  = lmt_memory_malloc((size_t) slices * 2 * sizeof(double));

    if (! heights) {
        return luaL_error(L, "out of memory in render.profile");
    }

    double *depths = heights + slices;

    if (threshold < 1) { threshold = 1; }

    for (int i = 0; i < slices; i++) {
        heights[i] = -INFINITY;
        depths[i]  = -INFINITY;
    }

    /* row-major pass over the bytemap (the column-major alternative has a nx·nz stride),
       updating the first and last inked row per column */

    int *col_first = lmt_memory_malloc((size_t) nx * sizeof(int));
    int *col_last  = lmt_memory_malloc((size_t) nx * sizeof(int));
    if (! col_first || ! col_last) {
        if (col_first) { lmt_memory_free(col_first); }
        if (col_last)  { lmt_memory_free(col_last); }
        lmt_memory_free(heights);
        return luaL_error(L, "out of memory in render.profile");
    }
    for (int x = 0; x < nx; x++) {
        col_first[x] = -1;
        col_last[x]  = -1;
    }
    for (int y = 0; y < ny; y++) {
        const unsigned char *row_ptr = bm->data + (size_t) y * (size_t) nx * (size_t) nz;
        for (int x = 0; x < nx; x++) {
            if (bytemap_pixel_byte(bm, row_ptr + (size_t) x * (size_t) nz) >= threshold) {
                if (col_first[x] < 0) {
                    col_first[x] = y;
                }
                col_last[x] = y;
            }
        }
    }
    for (int x = 0; x < nx; x++) {
        int first = col_first[x];
        if (first >= 0) {
            /* the top of the highest row with ink and the bottom of the lowest, in pixels */
            double height = flip_y ? (double) (bm->oy - first)        : (double) (col_last[x] + 1 - bm->oy);
            double depth  = flip_y ? (double) (col_last[x] + 1 - bm->oy) : (double) (bm->oy - first);
            int    slice  = (int) floor(((double) x + 0.5) / columns);
            heights[slice] = fmax(heights[slice], height);
            depths [slice] = fmax(depths [slice], depth);
        }
    }
    lmt_memory_free(col_first);
    lmt_memory_free(col_last);

    lua_createtable(L, 0, 4);
    lua_pushnumber(L, - (double) bm->ox / scale);
    lua_setfield(L, -2, "first");
    lua_pushnumber(L, columns / scale);
    lua_setfield(L, -2, "step");
    lua_createtable(L, slices, 0);
    for (int i = 0; i < slices; i++) {
        lua_pushnumber(L, isfinite(heights[i]) ? heights[i] / scale : 0.0);
        lua_rawseti(L, -2, i + 1);
    }
    lua_setfield(L, -2, "heights");
    lua_createtable(L, slices, 0);
    for (int i = 0; i < slices; i++) {
        lua_pushnumber(L, isfinite(depths[i]) ? depths[i] / scale : 0.0);
        lua_rawseti(L, -2, i + 1);
    }
    lua_setfield(L, -2, "depths");
    lmt_memory_free(heights);
    return 1;
}

static struct luaL_Reg renderlib_function_list[] = {
    { "glyph",      renderlib_glyph      },
    { "chamfer",    renderlib_chamfer    },
    { "scorepair",  renderlib_scorepair  },
    { "heatmap",    renderlib_heatmap    },
    { "scankern",   renderlib_scankern   },
    { "protrusion", renderlib_protrusion },
    { "corners",    renderlib_corners    },
    { "expansion",  renderlib_expansion  },
    { "outline",    renderlib_outline    },
    { "profile",    renderlib_profile    },
    { NULL,         NULL                 },
};

int luaopen_render(lua_State *L)
{
    lua_newtable(L);
    luaL_setfuncs(L, renderlib_function_list, 0);
    return 1;
}