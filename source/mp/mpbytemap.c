/*
    See license.txt in the root of this project.
*/

# include "mpinternal.h"

bytemap_data *mp_bytemap_get_by_index(MP mp, int index)
{
    if (index >= 0 && index < mp->memory_pool[mp_bytemaps_pool].max) {
        if (mp->bytemaps[index].data) {
            return &(mp->bytemaps[index]);
        }
    }
    /*tex
        We don't need to allocate as this is catched at the \LUA\ end and
        only access to valid bytemaps make sense.
    */
    return NULL;
}

int mp_bytemap_new_by_index(MP mp, int index, int nx, int ny, int nz, unsigned char *data)
{
    return mp_bytemap_ensure(mp, index) && mp_aux_bytemap_allocate(mp, index, nx, ny, nz, data);
}

char * mp_bytemap_get_value(MP mp, int index, int *nx, int *ny, int *nz)
{
    if (index >= 0 && index < mp->memory_pool[mp_bytemaps_pool].max && mp->bytemaps[index].data) {
        return bytemap_get_value(&(mp->bytemaps[index]), nx, ny, nz);
    } else {
        return NULL;
    }
}

int mp_aux_bytemap_get_byte(MP mp, bytemap_data *bytemap, mp_number *source) /* todo */
{
    if (bytemap->options & bytemap_option_posit) {
        posit8_t p = convertDoubleToP8(mp_number_to_double(*source));
        return (int) p.v;
    } else {
        return (int) mp_round_unscaled(*source);
    }
}

int mp_bytemap_grow(MP mp) /* todo */
{
    int oldmax = mp->memory_pool[mp_bytemaps_pool].max;
    int newmax = oldmax + mp->memory_pool[mp_bytemaps_pool].step;
    if (newmax > max_bytemaps) {
        newmax = max_bytemaps;
    }
    if (newmax <= oldmax) {
        return 0;
    } else {
        size_t newsize = (size_t) (newmax + 1) * sizeof(bytemap_data);
        bytemap_data *bytemaps = mp_memory_reallocate(mp->bytemaps, newsize);
        if (bytemaps == NULL) {
            return 0;
        }
        mp->bytemaps = bytemaps;
        for (int index = oldmax; index < newmax; index++) {
            mp->bytemaps[index] = (bytemap_data) {
                .data    = NULL,
                .nx      = 0,
                .ny      = 0,
                .nz      = 0,
                .ox      = 0,
                .oy      = 0,
                .options = 0,
                .model   = bytemap_gray,
            };
        }
        mp->memory_pool[mp_bytemaps_pool].max = newmax;
    }
    return 1;
}

void mp_aux_reset_bytemap(MP mp, int index) /* done */
{
    if (mp->bytemaps[index].options & bytemap_option_persistent) {
        /* don't free */
    } else if (bytemap_reset(&(mp->bytemaps[index]),&(mp->memory_pool[mp_bytemap_data_pool].count))) {
        mp->memory_pool[mp_bytemaps_pool].used--;
    }
}

void mp_aux_reset_bytemaps(MP mp) /* todo */
{
    if (mp->memory_pool[mp_bytemaps_pool].used) {
        for (int index = 0; index < mp->memory_pool[mp_bytemaps_pool].max; index++) {
            if (mp_bytemap_valid_data(mp, index)) {
                mp_aux_reset_bytemap(mp, index);
                if (! mp->memory_pool[mp_bytemaps_pool].used) {
                    break;
                }
            }
        }
    }
}

void mp_bytemap_bounds(MP mp, mp_node p, int c, int clip) /* done */
{
    (void) c;
    (void) clip; /* todo */
    switch (cur_exp_type) {
        case mp_numeric_type:
        case mp_known_type:
            {
                int index = (int) mp_round_unscaled(cur_exp_value_number);
                if (mp_bytemap_valid_data(mp, index)) {
                    bytemap_data b = mp->bytemaps[index];
                    int llx, lly, urx, ury;
                    unsigned char value = 0;
                    switch (p->type) {
                        case mp_numeric_type:  /* needed ? */
                        case mp_known_type:
                         // value = mp_valid_byte((int) mp_round_unscaled(mp_get_value_number(p)));
                            value = mp_valid_byte(mp_aux_bytemap_get_byte(mp, &(mp->bytemaps[index]), &(mp_get_value_number(p))));
                            break;
                        default:
                            /* error */
                            break;
                    }
                    bytemap_bounds(&b, value, &llx, &lly, &urx, &ury, 1);
                    mp_set_number_from_int(mp_minx, llx);
                    mp_set_number_from_int(mp_miny, ury);
                    mp_set_number_from_int(mp_maxx, urx);
                    mp_set_number_from_int(mp_maxy, lly);
                    mp_make_bounding_box(mp);
                }
            }
            break;
        default:
            /* error */
            break;
    }
}

void mp_bytemap_found(MP mp, mp_node p, int c) /* done */ /* todo */
{
    switch (cur_exp_type) {
        case mp_numeric_type:  /* needed ? */
        case mp_known_type:
            {
                int index = (int) mp_round_unscaled(cur_exp_value_number);
                int found = 0;
                switch (p->type) {
                    case mp_numeric_type:  /* needed ? */
                    case mp_known_type:
                         /* here posit */
                         if (mp_bytemap_valid_data(mp, index)) {
                             found = bytemap_has_byte_gray(&mp->bytemaps[index],
                                // (int) mp_round_unscaled(mp_get_value_number(mp_get_value_node(p)))
                                // (int) mp_round_unscaled(mp_get_value_number(p))
                                mp_aux_bytemap_get_byte(mp, &(mp->bytemaps[index]), &(mp_get_value_number(p)))
                            );
                         }
                        break;
                    case mp_pair_type:
                        if (mp_pair_is_known(mp_get_value_node(p))) {
                            /* here posit */
                            if (mp_bytemap_valid_data(mp, index)) {
                                found = bytemap_has_byte_range(&mp->bytemaps[index],
                                // (int) mp_round_unscaled(mp_get_value_number(mp_x_part(mp_get_value_node(p)))),
                                // (int) mp_round_unscaled(mp_get_value_number(mp_y_part(mp_get_value_node(p))))
                                   mp_aux_bytemap_get_byte(mp, &(mp->bytemaps[index]), &(mp_get_value_number(mp_x_part(mp_get_value_node(p))))),
                                   mp_aux_bytemap_get_byte(mp, &(mp->bytemaps[index]), &(mp_get_value_number(mp_y_part(mp_get_value_node(p)))))
                                );
                            }
                        }
                        break;
                    case mp_color_type:
                        if (mp_rgb_color_is_known(mp_get_value_node(p))) {
                            /* here posit */
                            if (mp_bytemap_valid_data(mp, index)) {
                                found = bytemap_has_byte_rgb(&mp->bytemaps[index],
                                    mp_aux_bytemap_get_byte(mp, &(mp->bytemaps[index]), &(mp_get_value_number(mp_red_part(mp_get_value_node(p))))),
                                    mp_aux_bytemap_get_byte(mp, &(mp->bytemaps[index]), &(mp_get_value_number(mp_green_part(mp_get_value_node(p))))),
                                    mp_aux_bytemap_get_byte(mp, &(mp->bytemaps[index]), &(mp_get_value_number(mp_blue_part(mp_get_value_node(p)))))
                                );
                            }
                        }
                        break;
                    default:
                        mp_bad_unary(mp, mp_bytemap_found_operation);
                        break;
                }
                mp_set_cur_exp_value_boolean(mp, found ? mp_true_operation : mp_false_operation);
                cur_exp_type = mp_boolean_type;
            }
            break;
        default:
            mp_bad_binary(mp, p, c);
            break;
    }
}

// integer approximation (299*256/1000 ≈ 77, 587*256/1000 ≈ 150, 114*256/1000 ≈ 29)

static inline int mp_aux_weighted(int r, int g, int b) /* todo */
{
 // return round(0.299 * r + 0.587 * g + 0.114 * b);
    return (77 * r + 150 * g + 29 * b + 128) >> 8;
}

void mp_bytemap_path(MP mp, mp_node p, int c) /* no need */
{
    (void) c;
    switch (cur_exp_type) {
        case mp_numeric_type:  /* needed ? */
        case mp_known_type:
            {
                int index = (int) mp_round_unscaled(cur_exp_value_number);
                mp_knot head = NULL;
                long count = 0;
                /*tex The limit is the |maxbytemappath| internal, with the compile-time value as fallback. */
                long maxk = mp_number_to_int(internal_value(mp_maxbytemappath_internal));
                if (maxk <= 0) {
                    maxk = bytemap_path_max_k;
                }
                if (mp_bytemap_valid_data(mp, index)) {
                    int nx = mp->bytemaps[index].nx;
                    int ny = mp->bytemaps[index].ny;
                    int nz = mp->bytemaps[index].nz;
                    switch (nz) {
                        case 1:
                            {
                                int value = -1;
                                int range = -1;
                                switch (p->type) {
                                    case mp_numeric_type:  /* needed ? */
                                    case mp_known_type:
                                     // value = (int) mp_round_unscaled(mp_get_value_number(p));
                                        value = mp_aux_bytemap_get_byte(mp, &(mp->bytemaps[index]), &(mp_get_value_number(p)));
                                        break;
                                    case mp_pair_type:
                                        if (mp_pair_is_known(mp_get_value_node(p))) {
                                         // value = (int) mp_round_unscaled(mp_get_value_number(mp_x_part(mp_get_value_node(p))));
                                         // range = (int) mp_round_unscaled(mp_get_value_number(mp_y_part(mp_get_value_node(p))));
                                            value = mp_aux_bytemap_get_byte(mp, &(mp->bytemaps[index]), &(mp_get_value_number(mp_x_part(mp_get_value_node(p)))));
                                            range = mp_aux_bytemap_get_byte(mp, &(mp->bytemaps[index]), &(mp_get_value_number(mp_y_part(mp_get_value_node(p)))));
                                        }
                                        break;
                                    case mp_color_type:
                                        if (mp_rgb_color_is_known(mp_get_value_node(p))) {
                                            /* here posit */
                                            value = mp_aux_weighted(
                                                mp_aux_bytemap_get_byte(mp, &(mp->bytemaps[index]), &(mp_get_value_number(mp_red_part(mp_get_value_node(p))))),
                                                mp_aux_bytemap_get_byte(mp, &(mp->bytemaps[index]), &(mp_get_value_number(mp_green_part(mp_get_value_node(p))))),
                                                mp_aux_bytemap_get_byte(mp, &(mp->bytemaps[index]), &(mp_get_value_number(mp_blue_part(mp_get_value_node(p)))))
                                            );
                                        }
                                        break;
                                    default:
                                        mp_bad_unary(mp, mp_bytemap_value_operation);
                                        break;
                                }
                                if (range > value) {
                                    /* can be a single loop and div/mod */
                                    unsigned char *p = mp->bytemaps[index].data;
                                    for (int y = 0; y < ny; y++) {
                                        for (int x = 0; x < nx; x++) {
                                            /* here posit */
                                            if (*p >= value && *p <= range) {
                                                if (++count > maxk) {
                                                    goto TOO_MANY;
                                                }
                                                mp_knot k = mp_simple_int_knot(mp, x, bm_current_y(ny,y));
                                                mp_append_knot_to_cycle(&head, k);
                                            }
                                            ++p;
                                        }
                                    }
                                } else if (value >= 0) {
                                    /* can be a single loop and div/mod */
                                    unsigned char *p = mp->bytemaps[index].data;
                                    for (int y = 0; y < ny; y++) {
                                        int yy = bm_current_y(ny,y);
                                        for (int x = 0; x < nx; x++) {
                                            /* here posit */
                                            if (*p++ == value) {
                                                if (++count > maxk) {
                                                    goto TOO_MANY;
                                                }
                                                mp_knot k = mp_simple_int_knot(mp, x, yy);
                                                mp_append_knot_to_cycle(&head, k);
                                            }
                                        }
                                    }
                                }
                            }
                            break;
                        case 3:
                            {
                                int r = -1;
                                int g = -1;
                                int b = -1;
                                switch (p->type) {
                                    case mp_numeric_type:  /* needed ? */
                                    case mp_known_type:
                                        r = mp_aux_bytemap_get_byte(mp, &(mp->bytemaps[index]), &(mp_get_value_number(p)));
                                        g = r;
                                        b = r;
                                        break;
                                    case mp_color_type:
                                        if (mp_rgb_color_is_known(mp_get_value_node(p))) {
                                            r = mp_aux_bytemap_get_byte(mp, &(mp->bytemaps[index]), &(mp_get_value_number(mp_red_part(mp_get_value_node(p)))));
                                            g = mp_aux_bytemap_get_byte(mp, &(mp->bytemaps[index]), &(mp_get_value_number(mp_green_part(mp_get_value_node(p)))));
                                            b = mp_aux_bytemap_get_byte(mp, &(mp->bytemaps[index]), &(mp_get_value_number(mp_blue_part(mp_get_value_node(p)))));
                                        }
                                        break;
                                    default:
                                        mp_bad_unary(mp, mp_bytemap_value_operation);
                                        break;
                                }
                                if (r >= 0) {
                                    /* can be a single loop and div/mod */
                                    unsigned char *bytes = mp->bytemaps[index].data;
                                    for (int y = 0; y < ny; y++) {
                                        int yy = bm_current_y(ny,y);
                                        for (int x = 0; x < nx; x++) {
                                            unsigned char red   = bytes[0];
                                            unsigned char green = bytes[1];
                                            unsigned char blue  = bytes[2];
                                            bytes += 3;
                                            if (red == r && green == g && blue == b) {
                                                if (++count > maxk) {
                                                    goto TOO_MANY;
                                                }
                                                mp_knot k = mp_simple_int_knot(mp, x, yy);
                                                mp_append_knot_to_cycle(&head, k);
                                            }
                                        }
                                    }
                                }
                            }
                            break;
                    }
                }
              TOO_MANY:
                if (count > maxk) {
                    if (head) {
                        mp_free_knot_list(mp, head);
                        head = NULL;
                    }
                    mp_back_error(
                        mp,
                        "Bytemap path has too many points",
                        "The resulting path would have more points than allowed, so I'm not making it."
                    );
                    mp_get_x_next(mp);
                }
                if (head) {
                    mp_set_cur_exp_knot(mp, head);
                    cur_exp_type = mp_path_type;
                } else {
                    /* what to do */
                }
            }
            break;
        default:
            /* error */
            break;
    }
}

void mp_bytemap_reduce(MP mp) /* done */
{
    mp_get_x_next(mp);
    mp_scan_primary(mp);
    switch (cur_exp_type) {
        case mp_numeric_type:
        case mp_known_type:
            {
                int index = (int) mp_round_unscaled(cur_exp_value_number);
                int method = 0;
                if (cur_cmd == mp_to_command) {
                    mp_get_x_next(mp);
                    mp_scan_primary(mp);
                    method = (int) mp_round_unscaled(cur_exp_value_number);
                }
                if (mp_bytemap_valid_data(mp, index)) {
                    bytemap_reduce(&(mp->bytemaps[index]), method, &(mp->memory_pool[mp_bytemap_data_pool].count));
                }
            }
            break;
        default:
            /* error */
            break;
    }
}

void mp_bytemap_reset_all(MP mp)
{
    mp_get_x_next(mp);
    mp_aux_reset_bytemaps(mp);
}

void mp_bytemap_set(MP mp) /* done */
{
    mp_get_x_next(mp);
    mp_scan_primary(mp);
    switch (cur_exp_type) {
        case mp_numeric_type:
        case mp_known_type:
            if (cur_cmd == mp_to_command) {
                int index = (int) mp_round_unscaled(cur_exp_value_number);
                mp_get_x_next(mp);
                mp_scan_primary(mp);
                switch (cur_exp_type) {
                    case mp_numeric_type:
                    case mp_known_type:
                        if (mp_bytemap_valid_data(mp, index)) {
                            /* here posit */
                            bytemap_slice_gray(
                                &(mp->bytemaps[index]),
                                0, 0, mp->bytemaps[index].nx, mp->bytemaps[index].ny,
                             // (int) mp_round_unscaled(cur_exp_value_number)
                                mp_aux_bytemap_get_byte(mp, &(mp->bytemaps[index]), &(cur_exp_value_number))
                            );
                        }
                        break;
                    case mp_color_type:
                        if (mp_rgb_color_is_known(mp_get_value_node(cur_exp_node))) {
                            if (mp_bytemap_valid_data(mp, index)) {
                                /* here posit */
                                bytemap_slice_rgb(
                                    &(mp->bytemaps[index]),
                                    0, 0, mp->bytemaps[index].nx, mp->bytemaps[index].ny,
                                    mp_aux_bytemap_get_byte(mp, &(mp->bytemaps[index]), &(mp_get_value_number(mp_red_part(mp_get_value_node(cur_exp_node))))),
                                    mp_aux_bytemap_get_byte(mp, &(mp->bytemaps[index]), &(mp_get_value_number(mp_green_part(mp_get_value_node(cur_exp_node))))),
                                    mp_aux_bytemap_get_byte(mp, &(mp->bytemaps[index]), &(mp_get_value_number(mp_blue_part(mp_get_value_node(cur_exp_node)))))
                                );
                            }
                        }
                        break;
                    default:
                        break;
                }
            }
            break;
        default:
            /* error */
            break;
    }
}

void mp_bytemap_set_byte(MP mp) /* done */ /* todo */
{
    mp_get_x_next(mp);
    mp_scan_primary(mp);
    switch (cur_exp_type) {
        case mp_pair_type:
            if (cur_cmd == mp_of_command) {
                if (mp_pair_is_known(mp_get_value_node(cur_exp_node))) {
                    int x = (int) mp_round_unscaled(mp_get_value_number(mp_x_part(mp_get_value_node(cur_exp_node))));
                    int y = (int) mp_round_unscaled(mp_get_value_number(mp_y_part(mp_get_value_node(cur_exp_node))));
                    mp_get_x_next(mp);
                    mp_scan_primary(mp);
                    switch (cur_exp_type) {
                        case mp_numeric_type:
                        case mp_known_type:
                            if (cur_cmd == mp_to_command) {
                                int index = (int) mp_round_unscaled(cur_exp_value_number);
                                mp_get_x_next(mp);
                                mp_scan_primary(mp);
                                switch (cur_exp_type) {
                                    case mp_numeric_type:
                                    case mp_known_type:
                                        if (mp_bytemap_valid_data(mp, index)) {
                                            x += mp->bytemaps[index].ox;
                                            y += mp->bytemaps[index].oy;
                                         // mp_aux_set_bytemap_gray(
                                            bytemap_set_gray(
                                                &(mp->bytemaps[index]),
                                                x, y,
                                                mp_aux_bytemap_get_byte(mp, &(mp->bytemaps[index]), &(cur_exp_value_number))
                                            );
                                        }
                                        break;
                                    case mp_color_type:
                                        if (mp_rgb_color_is_known(mp_get_value_node(cur_exp_node))) {
                                            if (mp_bytemap_valid_data(mp, index)) {
                                                x += mp->bytemaps[index].ox;
                                                y += mp->bytemaps[index].oy;
                                             // mp_aux_set_bytemap_rgb(
                                                bytemap_set_rgb(
                                                    &(mp->bytemaps[index]),
                                                    x, y,
                                                    mp_aux_bytemap_get_byte(mp, &(mp->bytemaps[index]), &(mp_get_value_number(mp_red_part(mp_get_value_node(cur_exp_node))))),
                                                    mp_aux_bytemap_get_byte(mp, &(mp->bytemaps[index]), &(mp_get_value_number(mp_green_part(mp_get_value_node(cur_exp_node))))),
                                                    mp_aux_bytemap_get_byte(mp, &(mp->bytemaps[index]), &(mp_get_value_number(mp_blue_part(mp_get_value_node(cur_exp_node)))))
                                                );
                                            }
                                        }
                                        break;
                                    default:
                                        break;
                                }
                            }
                            break;
                        case mp_color_type:
                            if (cur_cmd == mp_to_command) {
                                /* todo */
                            }
                            break;
                        case mp_cmykcolor_type:
                            if (cur_cmd == mp_to_command) {
                                /* todo */
                            }
                            break;
                        default:
                            break;
                    }
                }
            }
            break;
        case mp_color_type:
            if (cur_cmd == mp_of_command) {
                if (mp_rgb_color_is_known(mp_get_value_node(cur_exp_node))) {
                    int x = (int) mp_round_unscaled(mp_get_value_number(mp_red_part(mp_get_value_node(cur_exp_node))));
                    int y = (int) mp_round_unscaled(mp_get_value_number(mp_green_part(mp_get_value_node(cur_exp_node))));
                    int z = (int) mp_round_unscaled(mp_get_value_number(mp_blue_part(mp_get_value_node(cur_exp_node))));
                    mp_get_x_next(mp);
                    mp_scan_primary(mp);
                    switch (cur_exp_type) {
                        case mp_numeric_type:
                        case mp_known_type:
                            if (cur_cmd == mp_to_command) {
                                int index = (int) mp_round_unscaled(cur_exp_value_number);
                                mp_get_x_next(mp);
                                mp_scan_primary(mp);
                                switch (cur_exp_type) {
                                    case mp_numeric_type:
                                    case mp_known_type:
                                        if (mp_bytemap_valid_data(mp, index)) {
                                            x += mp->bytemaps[index].ox;
                                            y += mp->bytemaps[index].oy;
                                            mp_aux_set_bytemap_channel(
                                                &(mp->bytemaps[index]),
                                                x, y, z,
                                                mp_aux_bytemap_get_byte(mp, &(mp->bytemaps[index]), &(cur_exp_value_number))
                                            );
                                        }
                                        break;
                                    default:
                                        break;
                                }
                            }
                            break;
                        case mp_color_type:
                            if (cur_cmd == mp_to_command) {
                                /* todo */
                            }
                            break;
                        case mp_cmykcolor_type:
                            if (cur_cmd == mp_to_command) {
                                /* todo */
                            }
                            break;
                        default:
                            break;
                    }
                }
            }
            break;
        case mp_cmykcolor_type:
            if (cur_cmd == mp_of_command) {
                if (mp_cmyk_color_is_known(mp_get_value_node(cur_exp_node))) {
                    int x = (int) mp_round_unscaled(mp_get_value_number(mp_cyan_part(mp_get_value_node(cur_exp_node))));
                    int y = (int) mp_round_unscaled(mp_get_value_number(mp_magenta_part(mp_get_value_node(cur_exp_node))));
                    int dx = (int) mp_round_unscaled(mp_get_value_number(mp_yellow_part(mp_get_value_node(cur_exp_node))));
                    int dy = (int) mp_round_unscaled(mp_get_value_number(mp_black_part(mp_get_value_node(cur_exp_node))));
                    mp_get_x_next(mp);
                    mp_scan_primary(mp);
                    switch (cur_exp_type) {
                        case mp_numeric_type:
                        case mp_known_type:
                            if (cur_cmd == mp_to_command) {
                                int index = (int) mp_round_unscaled(cur_exp_value_number);
                                mp_get_x_next(mp);
                                mp_scan_primary(mp);
                                if (mp_bytemap_valid_data(mp, index)) {
                                    x += mp->bytemaps[index].ox;
                                    y += mp->bytemaps[index].oy;
                                    if (x >= 0 && y >= 0 && x < mp->bytemaps[index].nx && y < mp->bytemaps[index].ny) {
                                        switch (cur_exp_type) {
                                            case mp_numeric_type:
                                            case mp_known_type:
                                                bytemap_slice_gray(
                                                    &(mp->bytemaps[index]),
                                                    x, y, dx, dy,
                                                    mp_aux_bytemap_get_byte(mp, &(mp->bytemaps[index]), &(cur_exp_value_number))
                                                );
                                                break;
                                            case mp_pair_type:
                                                if (mp_pair_is_known(mp_get_value_node(cur_exp_node))) {
                                                    bytemap_slice_range(
                                                        &(mp->bytemaps[index]),
                                                        x, y, dx, dy,
                                                        (int) mp_round_unscaled(mp_get_value_number(mp_x_part(mp_get_value_node(cur_exp_node)))),
                                                        (int) mp_round_unscaled(mp_get_value_number(mp_y_part (mp_get_value_node(cur_exp_node))))
                                                    );
                                                }
                                                break;
                                            case mp_color_type:
                                                if (mp_rgb_color_is_known(mp_get_value_node(cur_exp_node))) {
                                                    /* here posit */
                                                    bytemap_slice_rgb(
                                                        &(mp->bytemaps[index]),
                                                        x, y, dx, dy,
                                                        mp_aux_bytemap_get_byte(mp, &(mp->bytemaps[index]), &(mp_get_value_number(mp_red_part  (mp_get_value_node(cur_exp_node))))),
                                                        mp_aux_bytemap_get_byte(mp, &(mp->bytemaps[index]), &(mp_get_value_number(mp_green_part(mp_get_value_node(cur_exp_node))))),
                                                        mp_aux_bytemap_get_byte(mp, &(mp->bytemaps[index]), &(mp_get_value_number(mp_blue_part (mp_get_value_node(cur_exp_node)))))
                                                    );
                                                }
                                                break;
                                            default:
                                                break;
                                        }
                                    }
                                }
                            }
                            break;
                        case mp_color_type:
                            if (cur_cmd == mp_to_command) {
                                /* todo */
                            }
                            break;
                        case mp_cmykcolor_type:
                            if (cur_cmd == mp_to_command) {
                                /* todo */
                            }
                            break;
                        default:
                            break;
                    }
                }
            }
            break;
        default:
            /* error */
            break;
    }
}

void mp_bytemap_set_offset(MP mp) /* todo */
{
    mp_get_x_next(mp);
    mp_scan_primary(mp);
    if (cur_exp_type == mp_pair_type) {
        if (cur_cmd == mp_of_command) {
            if (mp_pair_is_known(mp_get_value_node(cur_exp_node))) {
                int x = (int) mp_round_unscaled(mp_get_value_number(mp_x_part(mp_get_value_node(cur_exp_node))));
                int y = (int) mp_round_unscaled(mp_get_value_number(mp_y_part(mp_get_value_node(cur_exp_node))));
                mp_get_x_next(mp);
                mp_scan_primary(mp);
                switch (cur_exp_type) {
                    case mp_numeric_type:
                    case mp_known_type:
                        {
                            int index = (int) mp_round_unscaled(cur_exp_value_number);
                            if (mp_bytemap_valid_data(mp, index)) {
                                mp->bytemaps[index].ox = x;
                                mp->bytemaps[index].oy = y;
                            }
                        }
                        break;
                    default:
                        break;
                }
            }
        }
    }
}

