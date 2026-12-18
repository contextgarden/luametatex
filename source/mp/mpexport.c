/*
    See license.txt in the root of this project.
*/

# include "mpinternal.h"

static void                   mp_free_knot_object_node     (MP mp, mp_knot_object_node p);
static void                   mp_free_dash_object_node     (MP mp, mp_dash_object_node p);
static mp_knot_object_node    mp_new_graphic_knot          (MP mp);
static mp_knot_object_node    mp_export_path               (MP mp, mp_knot p);
static mp_knot_object_node    mp_export_knot_list          (MP mp, mp_knot p);
static mp_graphic_object_node mp_new_graphic_object        (MP mp, int type);
static mp_edge_object_node    mp_new_edge_object_node      (MP mp);
static mp_dash_object_node    mp_new_dash_object_node      (MP mp);
static mp_dash_object_node    mp_export_dashes             (MP mp, mp_shape_node q, mp_number *w);
static void                   mp_do_graphic_free_dashes    (MP mp, mp_dash_object_node dl);
static void                   mp_do_graphic_free_knot_list (MP mp, mp_knot_object_node p);
static mp_dash_object_node    mp_export_dashes             (MP mp, mp_shape_node q, mp_number *w);
static void                   mp_free_edge_object_node     (MP mp, mp_edge_object_node p);
static void                   mp_free_shape_object_node    (MP mp, mp_shape_object_node p);
static void                   mp_free_start_object_node    (MP mp, mp_start_object_node p);
static void                   mp_free_stop_object_node     (MP mp, mp_stop_object_node p);
static mp_edge_object_node    mp_new_edge_object_node      (MP mp);
static mp_graphic_object_node mp_new_graphic_object        (MP mp, int type);

mp_edge_object_node mp_graphic_export(MP mp, mp_edge_header_node h)
{
    mp_node p;                                            /*tex the current graphical object */
    mp_edge_object_node hh = mp_new_edge_object_node(mp); /*tex the first graphical object */
    mp_graphic_object_node hp = NULL;                     /*tex the current graphical object */
    mp_set_bbox(mp, h, 1);
    hh->parent = mp;
    hh->body = NULL;
    hh->next = NULL;
    hh->minx = mp_number_to_double(h->minx);
    hh->minx = fabs(hh->minx) < 0.00001 ? 0 : hh->minx;
    hh->miny = mp_number_to_double(h->miny);
    hh->miny = fabs(hh->miny) < 0.00001 ? 0 : hh->miny;
    hh->maxx = mp_number_to_double(h->maxx);
    hh->maxx = fabs(hh->maxx) < 0.00001 ? 0 : hh->maxx;
    hh->maxy = mp_number_to_double(h->maxy);
    hh->maxy = fabs(hh->maxy) < 0.00001 ? 0 : hh->maxy;
    hh->charcode = (int) mp_round_unscaled(internal_value(mp_char_code_internal));
    hh->width = mp_number_to_double(internal_value(mp_char_wd_internal));
    hh->height = mp_number_to_double(internal_value(mp_char_ht_internal));
    hh->depth = mp_number_to_double(internal_value(mp_char_dp_internal));
    hh->italic = mp_number_to_double(internal_value(mp_char_ic_internal));
    p = mp_edge_list(h)->link;
    while (p != NULL) {
        int graphictype = (p->type - mp_fill_node_type) + 1;
        mp_graphic_object_node hq = mp_new_graphic_object(mp, graphictype);
        switch (p->type) {
            /* todo: share code between fill and stroked */
            case mp_fill_node_type:
                {
                    mp_shape_node p0 = (mp_shape_node) p;
                    mp_shape_object_node tf = (mp_shape_object_node) hq;
                    graphic_pen_ptr(tf) = mp_export_knot_list(mp, mp_pen_ptr(p0));
                    if ((mp_pen_ptr(p0) == NULL) || mp_pen_is_elliptical(mp_pen_ptr(p0))) {
                        graphic_path_ptr(tf) = mp_export_knot_list(mp, mp_path_ptr(p0));
                    } else {
                        mp_knot pc = mp_copy_path(mp, mp_path_ptr(p0));
                        mp_knot pp = mp_make_envelope(mp, pc, mp_pen_ptr(p0), p0->linejoin, 0, &(p0->miterlimit));
                        graphic_path_ptr(tf) = mp_export_knot_list(mp, pp);
                        mp_free_knot_list(mp, pp);
                        pc = mp_htap_ypoc(mp, mp_path_ptr(p0));
                        pp = mp_make_envelope(mp, pc, mp_pen_ptr((mp_shape_node) p), p0->linejoin, 0, &(p0->miterlimit));
                        graphic_htap_ptr(tf) = mp_export_knot_list(mp, pp);
                        mp_free_knot_list(mp, pp);
                    }
                    mp_graphic_export_color(tf, p0);
                    mp_graphic_export_scripts(tf, p);
                    graphic_linejoin_val(tf) = p0->linejoin;
                    graphic_curvature_val(tf) = p0->curvature;
                    graphic_accuracy_val(tf) = p0->accuracy;
                    graphic_mesh_val(tf) = p0->mesh;
                    graphic_stacking_val(tf) = p0->stacking;
                    graphic_bytemap_val(tf) = mp_bytemap_get_value(mp, p0->bytemap, &(graphic_bytemap_nx_val(tf)), &(graphic_bytemap_ny_val(tf)), &(graphic_bytemap_nz_val(tf)));
                    graphic_maskmap_val(tf) = mp_bytemap_get_value(mp, p0->maskmap, &(graphic_maskmap_nx_val(tf)), &(graphic_maskmap_ny_val(tf)), &(graphic_maskmap_nz_val(tf)));
                    graphic_miterlimit_val(tf) = mp_number_to_double(p0->miterlimit);
                }
                break;
            case mp_stroked_node_type:
                {
                    mp_number d_width; /*tex The current pen width. */
                    mp_shape_node p0 = (mp_shape_node) p;
                    mp_shape_object_node ts = (mp_shape_object_node) hq;
                    graphic_pen_ptr(ts) = mp_export_knot_list(mp, mp_pen_ptr(p0));
                    mp_new_number(d_width);
                    mp_get_pen_scale(mp, &d_width, mp_pen_ptr(p0));
                    if (mp_pen_is_elliptical(mp_pen_ptr(p0))) {
                        graphic_path_ptr(ts) = mp_export_knot_list(mp, mp_path_ptr(p0));
                    } else {
                        mp_knot pc = mp_copy_path(mp, mp_path_ptr(p0));
                        int t = p0->linecap;
                        if (mp_left_type(pc) != mp_endpoint_knot) {
                            mp_left_type(mp_insert_knot(mp, pc, &(pc->x_coord), &(pc->y_coord))) =  mp_endpoint_knot;
                            mp_right_type(pc) = mp_endpoint_knot;
                            pc = mp_next_knot(pc);
                            t = 1;
                        }
                        pc = mp_make_envelope(mp, pc, mp_pen_ptr(p0), p0->linejoin, (int) t, &(p0->miterlimit));
                        graphic_path_ptr(ts) = mp_export_knot_list(mp, pc);
                        mp_free_knot_list(mp, pc);
                    }
                    mp_graphic_export_color(ts, p0);
                    mp_graphic_export_scripts(ts, p);
                    graphic_linejoin_val(ts) = p0->linejoin;
                    graphic_miterlimit_val(ts) = mp_number_to_double(p0->miterlimit);
                    graphic_curvature_val(ts) = p0->curvature;
                    graphic_accuracy_val(ts) = p0->accuracy;
                    graphic_mesh_val(ts) = p0->mesh;
                    graphic_linecap_val(ts) = p0->linecap;
                    graphic_stacking_val(ts) = p0->stacking;
                    graphic_bytemap_val(ts) = mp_bytemap_get_value(mp, p0->bytemap, &(graphic_bytemap_nx_val(ts)), &(graphic_bytemap_ny_val(ts)), &(graphic_bytemap_nz_val(ts)));
                    graphic_maskmap_val(ts) = mp_bytemap_get_value(mp, p0->maskmap, &(graphic_maskmap_nx_val(ts)), &(graphic_maskmap_ny_val(ts)), &(graphic_maskmap_nz_val(ts)));
                    graphic_dash_ptr(ts) = mp_export_dashes(mp, p0, &d_width);
                    mp_free_number(d_width);
                }
                break;
            case mp_start_clip_node_type:
            case mp_start_group_node_type:
            case mp_start_bounds_node_type:
                {
                    mp_start_node p0 = (mp_start_node) p;
                    mp_start_object_node tb = (mp_start_object_node) hq;
                    graphic_path_ptr(tb) = mp_export_knot_list(mp, mp_path_ptr((mp_start_node) p));
                    graphic_stacking_val(tb) = p0->stacking;
                    mp_graphic_export_scripts(tb, p);
                }
                break;
            case mp_stop_clip_node_type:
            case mp_stop_group_node_type:
            case mp_stop_bounds_node_type:
                {
                    mp_stop_node p0 = (mp_stop_node) p;
                    mp_stop_object_node tb = (mp_stop_object_node) hq;
                    graphic_stacking_val(tb) = p0->stacking;
                }
                break;
            default:
                break;
        }
        if (hh->body == NULL) {
            hh->body = hq;
        } else {
            graphic_link(hp) = hq;
        }
        hp = hq;
        p = p->link;
    }
    return hh;
}

static mp_dash_object_node mp_export_dashes(MP mp, mp_shape_node q, mp_number *w)
{
    mp_dash_node h = (mp_dash_node) mp_dash_ptr(q);
    if (h == NULL || mp_get_dash_list(h) == mp->null_dash) {
        return NULL;
    } else {
        mp_dash_object_node d;
        mp_dash_node p;
        mp_number scf; /* scale factor */
        mp_number dashoff;
        double *dashes = NULL;
        mp_new_number(scf);
        p = mp_get_dash_list(h);
        mp_get_pen_scale(mp, &scf, mp_pen_ptr(q));
        if (mp_number_zero(scf)) {
            if (mp_number_zero(*w)) {
                mp_number_clone(scf, q->dashscale);
            } else {
                mp_free_number(scf);
                return NULL;
            }
        } else {
            mp_number ret;
            mp_new_number(ret);
            mp_make_scaled(ret, *w, scf);
            mp_take_scaled(scf, ret, q->dashscale);
            mp_free_number(ret);
        }
        mp_number_clone(*w, scf);
        d = mp_new_dash_object_node(mp);
        /*tex |null_dash->start_x| is read as sentinel when the dash walk reaches the end. */
        mp_set_number_from_addition(mp->null_dash->start_x, p->start_x, h->dash_y);
        {
            int num_dashes = 1;
            mp_number ret, arg1;
            mp_new_number(ret);
            mp_new_number(arg1);
            mp_new_number(dashoff);
            /*tex Count first, then allocate once: realloc per dash would be quadratic. */
            {
                int n = 0;
                for (mp_dash_node t = mp_get_dash_list(h); t != mp->null_dash; t = (mp_dash_node) t->link) {
                    n++;
                }
                dashes = mp_memory_allocate((size_t) (2 * n + 1) * sizeof(double));
                if (dashes == NULL) {
                    mp_free_number(ret);
                    mp_free_number(arg1);
                    mp_free_number(dashoff);
                    mp_free_number(scf);
                    mp_free_dash_object_node(mp, d);
                    return NULL;
                }
            }
            while (p != mp->null_dash) {
                mp_set_number_from_subtraction(arg1, p->stop_x, p->start_x);
                mp_take_scaled(ret, arg1, scf);
                dashes[(num_dashes - 1)] = mp_number_to_double(ret);
                mp_set_number_from_subtraction(arg1, ((mp_dash_node) p->link)->start_x, p->stop_x);
                mp_take_scaled(ret, arg1, scf);
                dashes[(num_dashes)] = mp_number_to_double(ret);
                dashes[(num_dashes + 1)] = -1.0; /* terminus */
                num_dashes += 2;
                p = (mp_dash_node) p->link;
            }
            d->array = dashes;
            mp_dash_offset(mp, &dashoff, h);
            mp_take_scaled(ret, dashoff, scf);
            d->offset = mp_number_to_double(ret);
            mp_free_number(ret);
            mp_free_number(arg1);
        }
        mp_free_number(dashoff);
        mp_free_number(scf);
        return d;
    }
}

static mp_dash_object_node mp_new_dash_object_node(MP mp)
{
    mp_dash_object_node p = mp->memory_pool[mp_dash_object_pool].list;
    mp->memory_pool[mp_dash_object_pool].used++;
    if (mp->memory_pool[mp_dash_object_pool].used > mp->memory_pool[mp_dash_object_pool].max) {
        mp->memory_pool[mp_dash_object_pool].max = mp->memory_pool[mp_dash_object_pool].used;
    }
    if (p) {
        mp->memory_pool[mp_dash_object_pool].list = p->link;
        mp->memory_pool[mp_dash_object_pool].pool--;
    } else {
        p = mp_memory_allocate(sizeof(mp_dash_object));
    }
    p->link = NULL;
    return p;
}

mp_edge_header_node mp_find_edges_var(MP mp, mp_node t)
{
    mp_edge_header_node cur_edges = NULL;
    mp_node p = mp_find_variable(mp, t);
    if (p == NULL) {
        char *msg = mp_obliterated(mp, t);
        mp_back_error(
            mp,
            msg,
            "It seems you did a nasty thing --- probably by accident, but nevertheless you\n"
            "nearly hornswoggled me ... While I was evaluating the right-hand side of thisn"
            "command, something happened, and the left-hand side is no longer a variable! So In"
            "won't change anything."
        );
        mp_memory_free(msg);
        mp_get_x_next(mp);
    } else if (p->type != mp_picture_type) {
        mp_string sname;
        int selector = mp->selector;
        mp->selector = mp_new_string_selector;
        mp_show_token_list(mp, t, NULL);
        sname = mp_make_string(mp);
        mp->selector = selector;
        mp_formatted_back_error(mp, "I was looking for a 'known' picture variable. So I'll not change anything just\n"
            "now.", "Variable %s is the wrong type(%s)", mp_str(mp, sname), mp_type_string(p->type));
;
        mp_get_x_next(mp);
    } else {
        mp_set_value_node(p, (mp_node) mp_private_edges(mp, (mp_edge_header_node) mp_get_value_node(p)));
        cur_edges = (mp_edge_header_node) mp_get_value_node(p);
    }
    mp_flush_node_list(mp, t);
    return cur_edges;
}

static mp_edge_object_node mp_new_edge_object_node(MP mp)
{
    mp_edge_object_node p = mp->memory_pool[mp_edge_object_pool].list;
    mp->memory_pool[mp_edge_object_pool].used++;
    if (mp->memory_pool[mp_edge_object_pool].used > mp->memory_pool[mp_edge_object_pool].max) {
        mp->memory_pool[mp_edge_object_pool].max = mp->memory_pool[mp_edge_object_pool].used;
    }
    if (p) {
        mp->memory_pool[mp_edge_object_pool].list = p->link;
        mp->memory_pool[mp_edge_object_pool].pool--;
    } else {
        p = mp_memory_allocate(sizeof(mp_edge_object));
//        p->type = mp_edge_node_type;
    }
    p->link = NULL;
    return p;
}

static mp_graphic_object_node mp_new_graphic_object(MP mp, int type)
{
    switch (type) {
        case mp_fill_code:
        case mp_stroked_code:
            {
                mp_shape_object_node p = mp_new_shape_object_node(mp);
                memset(p, 0, sizeof(mp_shape_object));
                p->type = type;
                return (mp_graphic_object_node) p;
            }
        case mp_start_clip_code:
        case mp_start_group_code:
        case mp_start_bounds_code:
            {
                mp_start_object_node p = mp_new_start_object_node(mp);
                memset(p, 0, sizeof(mp_start_object));
                p->type = type;
                return (mp_graphic_object_node) p;
            }
        case mp_stop_clip_code:
        case mp_stop_group_code:
        case mp_stop_bounds_code:
            {
                mp_stop_object_node p = mp_new_stop_object_node(mp);
                memset(p, 0, sizeof(mp_stop_object));
                p->type = type;
                return (mp_graphic_object_node) p;
            }
    }
    return NULL;
}

static mp_knot_object_node mp_export_knot(MP mp, mp_knot p)
{
    mp_knot_object_node q = mp_new_graphic_knot(mp);
    q->x_coord    = mp_number_to_double(p->x_coord);
    q->y_coord    = mp_number_to_double(p->y_coord);
    q->left_x     = mp_number_to_double(p->left_x);
    q->left_y     = mp_number_to_double(p->left_y);
    q->right_x    = mp_number_to_double(p->right_x);
    q->right_y    = mp_number_to_double(p->right_y);
    q->left_type  = p->left_type;
    q->right_type = p->right_type;
    q->info       = p->info;
    q->originator = p->originator;
    q->state      = p->state;
    q->closed     = p->closed;
    q->prev       = NULL;
    q->next       = NULL;
    return q;
}

static mp_knot_object_node mp_export_knot_list(MP mp, mp_knot p)
{
    return p ? (mp_knot_object_node) mp_export_path(mp, p) : NULL;
}

static mp_knot_object_node mp_export_path(MP mp, mp_knot p)
{
    if (p == NULL) {
        return NULL;
    } else {
        mp_knot_object_node q = mp_export_knot(mp, p);
        mp_prev_knot(q) = q;
        mp_next_knot(q) = q;
        mp_knot pp = mp_next_knot(p);
        while (pp != p) {
            mp_knot_object_node k = mp_export_knot(mp, pp);
            mp_knot_object_node tail = mp_prev_knot(q);
            mp_prev_knot(k) = tail;
            mp_next_knot(k) = q;
            mp_next_knot(tail) = k;
            mp_prev_knot(q) = k;
            pp = mp_next_knot(pp);
        }
        return q;
    }
}

static mp_knot_object_node mp_new_graphic_knot(MP mp)
{
    mp_knot_object_node k = mp_new_knot_object_node(mp);
    memset(k, 0, sizeof(struct mp_knot_object));
    return k;
}

static void mp_do_graphic_free_dashes(MP mp, mp_dash_object_node dl) {
    if (dl) {
        mp_memory_free(dl->array);
        mp_free_dash_object_node(mp, dl);
    }
}

static void mp_do_graphic_free_knot_list(MP mp, mp_knot_object_node p)
{
    if (p) {
        mp_knot_object_node q = p;
        do {
            mp_knot_object_node r = (mp_knot_object_node) graphic_next_knot(q);
            mp_free_knot_object_node(mp, q);
            q = r;
        } while (q != p);
    }
}

static void mp_free_dash_object_node(MP mp, mp_dash_object_node p)
{
    mp->memory_pool[mp_dash_object_pool].used--;
    if (mp->memory_pool[mp_dash_object_pool].pool < mp->memory_pool[mp_dash_object_pool].kept) {
        mp->memory_pool[mp_dash_object_pool].pool++;
        p->link = mp->memory_pool[mp_dash_object_pool].list;
        mp->memory_pool[mp_dash_object_pool].list = p;
    } else {
        mp_memory_free(p);
    }
}

static void mp_free_edge_object_node(MP mp, mp_edge_object_node p)
{
    mp->memory_pool[mp_edge_object_pool].used--;
    if (mp->memory_pool[mp_edge_object_pool].pool < mp->memory_pool[mp_edge_object_pool].kept) {
        mp->memory_pool[mp_edge_object_pool].pool++;
        p->link = mp->memory_pool[mp_edge_object_pool].list;
        mp->memory_pool[mp_edge_object_pool].list = p;
    } else {
        mp_memory_free(p);
    }
}

static void mp_free_knot_object_node(MP mp, mp_knot_object_node p)
{
    mp->memory_pool[mp_knot_object_pool].used--;
    if (mp->memory_pool[mp_knot_object_pool].pool < mp->memory_pool[mp_knot_object_pool].kept) {
        mp->memory_pool[mp_knot_object_pool].pool++;
        p->link = mp->memory_pool[mp_knot_object_pool].list;
        mp->memory_pool[mp_knot_object_pool].list = p;
    } else {
        mp_memory_free(p);
    }
}

static void mp_free_shape_object_node(MP mp, mp_shape_object_node p)
{
    mp->memory_pool[mp_shape_object_pool].used--;
    if (mp->memory_pool[mp_shape_object_pool].pool < mp->memory_pool[mp_shape_object_pool].kept) {
        mp->memory_pool[mp_shape_object_pool].pool++;
        p->link = mp->memory_pool[mp_shape_object_pool].list;
        mp->memory_pool[mp_shape_object_pool].list = p;
    } else {
        mp_memory_free(p);
    }
}

static void mp_free_start_object_node(MP mp, mp_start_object_node p)
{
    mp->memory_pool[mp_start_object_pool].used--;
    if (mp->memory_pool[mp_start_object_pool].pool < mp->memory_pool[mp_start_object_pool].kept) {
        mp->memory_pool[mp_start_object_pool].pool++;
        p->link = mp->memory_pool[mp_start_object_pool].list;
        mp->memory_pool[mp_start_object_pool].list = p;
    } else {
        mp_memory_free(p);
    }
}

static void mp_free_stop_object_node(MP mp, mp_stop_object_node p)
{
    mp->memory_pool[mp_stop_object_pool].used--;
    if (mp->memory_pool[mp_stop_object_pool].pool < mp->memory_pool[mp_stop_object_pool].kept) {
        mp->memory_pool[mp_stop_object_pool].pool++;
        p->link = mp->memory_pool[mp_stop_object_pool].list;
        mp->memory_pool[mp_stop_object_pool].list = p;
    } else {
        mp_memory_free(p);
    }
}

void mp_flush_dash_object_pool(MP mp)
{
    mp_dash_object_node p = mp->memory_pool[mp_dash_object_pool].list;
    while (p) {
        mp_dash_object_node n = p->link;
        mp_memory_free(p);
        p = n;
    }
}

void mp_flush_edge_object_pool(MP mp)
{
    mp_edge_object_node p = mp->memory_pool[mp_edge_object_pool].list;
    while (p) {
        mp_edge_object_node n = p->link;
        mp_memory_free(p);
        p = n;
    }
}

void mp_graphic_free_object(MP mp, mp_graphic_object_node p)
{
    switch (graphic_type(p)) {
        case mp_fill_code:
        case mp_stroked_code:
            {
                mp_shape_object_node o = (mp_shape_object_node) p;
                mp_memory_free(graphic_pre_script(o));
                mp_memory_free(graphic_post_script(o));
                mp_do_graphic_free_knot_list(mp, graphic_pen_ptr(o));
                mp_do_graphic_free_knot_list(mp, graphic_path_ptr(o));
                if (graphic_htap_ptr(o)) {
                    mp_do_graphic_free_knot_list(mp, graphic_htap_ptr(o));
                }
                if (graphic_dash_ptr(o)) {
                    mp_do_graphic_free_dashes(mp, graphic_dash_ptr(o));
                }
                if (graphic_bytemap_val(o)) {
                    mp_memory_free(graphic_bytemap_val(o));
                }
                if (graphic_maskmap_val(o)) {
                    mp_memory_free(graphic_maskmap_val(o));
                }
                mp_free_shape_object_node(mp, o);
            }
            break;
        case mp_start_clip_code:
        case mp_start_group_code:
        case mp_start_bounds_code:
            {
                mp_start_object_node o = (mp_start_object_node) p;
                mp_memory_free(graphic_pre_script(o));
                mp_memory_free(graphic_post_script(o));
                mp_do_graphic_free_knot_list(mp, graphic_path_ptr(o));
                mp_free_start_object_node(mp, o);
            }
            break;
        case mp_stop_clip_code:
        case mp_stop_group_code:
        case mp_stop_bounds_code:
            mp_free_stop_object_node(mp, (mp_stop_object_node) p);
            break;
    }
}

void mp_graphic_free_objects(MP mp, mp_edge_object_node hh) /* called at the lua end */
{
    mp_graphic_object_node p = hh->body;
    while (p) {
        mp_graphic_object_node q = graphic_link(p);
        mp_graphic_free_object(mp, p);
        p = q;
    }
    mp_free_edge_object_node(mp, hh);
}

