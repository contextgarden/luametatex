/*
    See license.txt in the root of this project.
*/

# include "mpinternal.h"

static int  mp_scan_path       (MP mp);
static void mp_ship_out        (MP mp, mp_node h);
static void mp_do_write_string (MP mp, mp_string t);

static void mp_grow_internals(MP mp)
{
    int oldmax = mp->memory_pool[mp_internals_pool].max;
    int newmax = oldmax + mp->memory_pool[mp_internals_pool].step;
    if (newmax > mp_max_halfword) {
        mp_confusion(mp, "out of memory"); /* can't be reached */
    } else {
        size_t oldsize = (size_t) (oldmax + 1) * sizeof(mp_internal);
        size_t newsize = (size_t) (newmax + 1) * sizeof(mp_internal);
        mp_internal *internal = mp_memory_allocate(newsize);
        if (internal == NULL) {
            mp_confusion(mp, "out of memory");
        } else {
            for (int k = 0; k <= newmax; k++) {
                if (k <= oldmax) {
                    memcpy(internal + k, mp->internal + k, sizeof(mp_internal));
                } else {
                    memset(internal + k, 0, sizeof(mp_internal));
                    mp_new_number(((mp_internal *)(internal + k))->v.data.n);
                }
            }
            mp_memory_free(mp->internal);
            mp->internal = internal;
            mp->memory_pool[mp_internals_pool].max = newmax;
            mp->memory_pool[mp_internals_pool].count -= oldsize;
            mp->memory_pool[mp_internals_pool].count += newsize;
        }
    }
}

/* newinternal [numeric|string|boolean] [runscript] | [runscript] */

/* 0:allocate 1:push 2:pop 3:pushlogging 4:poplogging */

void mp_do_new_internal(MP mp)
{
    int the_type = mp_known_type;
    int run_script = 0;
    mp_get_next(mp); /* not mp_get_next(mp) because we don't want to expand runscript */
    if (cur_cmd == mp_type_name_command && cur_mod == mp_string_type_operation) {
        the_type = mp_string_type;
    } else if (cur_cmd == mp_type_name_command && cur_mod == mp_boolean_type_operation) {
        the_type = mp_boolean_type;
    } else if (cur_cmd == mp_type_name_command && cur_mod == mp_numeric_type_operation) {
        the_type = mp_numeric_type;
    } else if (! (cur_cmd == mp_type_name_command && cur_mod == mp_numeric_type_operation)) {
        mp_back_input(mp);
    }
    if (the_type == mp_known_type) {
        /*tex
            We do as traditional MP does.
        */
    } else {
        /*tex
            We have an explicit type and check for run_internal.
        */
        if (the_type == mp_numeric_type) {
            the_type = mp_known_type;
        }
        mp_get_next(mp); /* not mp_get_next(mp) because we don't want to expand runscript */
        if (cur_cmd == mp_runscript_command) {
            run_script = 1; /* run_internal */
        } else {
            mp_back_input(mp);
        }
    }
    do {
        int used = mp->memory_pool[mp_internals_pool].used;
        if (used >= mp->memory_pool[mp_internals_pool].max) {
            mp_grow_internals(mp);
        }
        ++used;
        mp->memory_pool[mp_internals_pool].used = used;
        mp_get_clear_symbol(mp);
        mp_set_eq_type(cur_sym, mp_internal_command);
        mp_set_eq_valent(cur_sym, used);
        mp_memory_free(internal_name(used));
        set_internal_name(used, mp_strdup(mp_str(mp, eq_text(cur_sym))));
        if (the_type == mp_string_type) {
            set_internal_string(used, mp_return_string(mp,""));
        } else {
            mp_set_number_to_zero(internal_value(used));
        }
        set_internal_type(used, the_type);
        set_internal_run(used, run_script);
        if (run_script) {
           mp->run_internal(mp, mp_initialize_internal_code, used, the_type, internal_name(used));
        }
        mp_get_x_next(mp);
    } while (cur_cmd == mp_comma_command);
}

/*tex

    Experimental feature:

    newbytemap 1 of (100,100) ;
    newbytemap 2 of (100,100) ;
    setbytemap 1 to 100 ;
    setbytemap 2 to 200 ;
    setbyte (3,4) of 1 to 123 ;
    setbyte (3,4,2,2) of 1 to 50 ;
    setbyte (3,4) of (1,2) to 150 ;

*/

/*
    We will move much of the bytemap code to an auxiliary module and eventually have an 'internal' that hold a bytemap
    reference.
*/



static int mp_bytemap_valid_by_index(MP mp, int index)
{
    return index >= 0 && index < mp->memory_pool[mp_bytemaps_pool].max;
}

int mp_bytemap_ensure(MP mp, int index)
{
    if (index < 0 || index >= max_bytemaps) {
        return 0;
    }
    while (index >= mp->memory_pool[mp_bytemaps_pool].max) {
        if (! mp_bytemap_grow(mp)) {
            return 0;
        }
    }
    return 1;
}

int mp_bytemap_valid_data(MP mp, int index)
{
    return mp_bytemap_valid_by_index(mp, index) && mp->bytemaps[index].data;
}


unsigned char mp_valid_byte(int value) /* todo */
{
    if (value < 0) {
        return 0;
    } else if (value > 255) {
        return 255;
    } else {
        return (unsigned char) value;
    }
}

// integer approximation (299*256/1000 ≈ 77, 587*256/1000 ≈ 150, 114*256/1000 ≈ 29)

inline int mp_aux_weighted(int r, int g, int b) /* todo */
{
 // return round(0.299 * r + 0.587 * g + 0.114 * b);
    return (77 * r + 150 * g + 29 * b + 128) >> 8;
}


static inline void mp_aux_bytemap_set_byte(MP mp, bytemap_data *bytemap, mp_number *target, int value)
{
    if (bytemap->options & bytemap_option_posit) {
        posit8_t p = { .v = (uint8_t) value };
        mp_set_number_from_double(*target, convertP8ToDouble(p));
    } else {
        mp_set_number_from_int(*target, value);
    }
}

void mp_aux_set_bytemap_channel(bytemap_data *bytemap, int x, int y, int z, int v)
{
    if (x >= 0 && y >= 0 && x < bytemap->nx && y < bytemap->ny && z >= 0 && z < bytemap->nz) {
        switch (bytemap->nz) {
            case 1:
                bytemap->data[bm_current_y(bytemap->ny,y) * bytemap->nx + x] = mp_valid_byte(v);
                break;
            case 3:
                /* todo: check overflow */
                bytemap->data[(bm_current_y(bytemap->ny,y) * bytemap->nx + x) * 3 + z] = mp_valid_byte(v);
                break;
        }
    }
}

int mp_aux_bytemap_allocate(MP mp, int index, int nx, int ny, int nz, unsigned char *data)
{
 // if (nx > 0 && ny > 0 && nx <= 0x4FFF && ny <= 0x4FFF) {
    if (bytemap_okay(nx, ny, nz)) {
        if (mp->bytemaps[index].data) {
            mp_memory_free(mp->bytemaps[index].data);
            mp->memory_pool[mp_bytemaps_pool].used--;
            mp->memory_pool[mp_bytemap_data_pool].count -=
                mp->bytemaps[index].nx * mp->bytemaps[index].ny * mp->bytemaps[index].nz;
        }
        {
            unsigned char *ndata = data ? data : mp_memory_clear_allocate((size_t) nx * ny * nz);
            if (ndata == NULL) {
                return 0;
            }
            mp->bytemaps[index] = (bytemap_data) {
                .data    = ndata,
                .nx      = nx,
                .ny      = ny,
                .nz      = nz,
                .ox      = 0,
                .oy      = 0,
                .options = 0,
                .model   = nz == 3 ? bytemap_rgb : bytemap_gray,
            };
        }
        mp->memory_pool[mp_bytemap_data_pool].count += nx * ny * nz;
        mp->memory_pool[mp_bytemaps_pool].used++;
        return 1;
    } else {
        return 0;
    }
}

/* begin of public */



/* end of public */

void mp_bytemap_copy(MP mp) /* done */
{
    mp_get_x_next(mp);
    mp_scan_primary(mp);
    switch (cur_exp_type) {
        case mp_numeric_type:
        case mp_known_type:
            if (cur_cmd == mp_to_command) {
                int oldindex = (int) mp_round_unscaled(cur_exp_value_number);
                mp_get_x_next(mp);
                mp_scan_primary(mp);
                switch (cur_exp_type) {
                    case mp_numeric_type:
                    case mp_known_type:
                        {
                            int newindex = (int) mp_round_unscaled(cur_exp_value_number);
                            if (mp_bytemap_valid_by_index(mp, oldindex) && mp_bytemap_ensure(mp, newindex)) {
                                bytemap_data *source = &(mp->bytemaps[oldindex]);
                                bytemap_data *target = &(mp->bytemaps[newindex]);
                                int target_had_data = target->data != NULL;
                                bytemap_copy(source, target, &(mp->memory_pool[mp_bytemap_data_pool].count));
                                if (! target_had_data && target->data) {
                                    mp->memory_pool[mp_bytemaps_pool].used++;
                                }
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

void mp_bytemap_clip(MP mp) /* done */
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
                        {
                         // int value = (int) mp_round_unscaled(cur_exp_value_number);
                            if (mp_bytemap_valid_data(mp, index)) {
                                bytemap_data *b = &mp->bytemaps[index];
                                int value = mp_aux_bytemap_get_byte(mp, b, &(cur_exp_value_number));
                                bytemap_clip(b, value, &(mp->memory_pool[mp_bytemap_data_pool].count));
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

void mp_bytemap_new(MP mp) /* todo */
{
    mp_get_x_next(mp);
    mp_scan_primary(mp);
    switch (cur_exp_type) {
        case mp_numeric_type:
        case mp_known_type:
            if (cur_cmd == mp_of_command) {
                int index = (int) mp_round_unscaled(cur_exp_value_number);
                int nx = 0;
                int ny = 0;
                int nz = 1;
                mp_get_x_next(mp);
                mp_scan_primary(mp);
                switch (cur_exp_type) {
                    case mp_numeric_type:
                    case mp_known_type:
                        if (mp_bytemap_ensure(mp, index)) {
                            nx = (int) mp_round_unscaled(cur_exp_value_number);
                            ny = 1;
                        }
                        break;
                    case mp_pair_type:
                        if (mp_bytemap_ensure(mp, index)) {
                            if (mp_pair_is_known(mp_get_value_node(cur_exp_node))) {
                                nx = (int) mp_round_unscaled(mp_get_value_number(mp_x_part(mp_get_value_node(cur_exp_node))));
                                ny = (int) mp_round_unscaled(mp_get_value_number(mp_y_part(mp_get_value_node(cur_exp_node))));
                            }
                        }
                        break;
                    case mp_color_type:
                        if (mp_bytemap_ensure(mp, index)) {
                            if (mp_rgb_color_is_known(mp_get_value_node(cur_exp_node))) {
                                nx = (int) mp_round_unscaled(mp_get_value_number(mp_red_part(mp_get_value_node(cur_exp_node))));
                                ny = (int) mp_round_unscaled(mp_get_value_number(mp_green_part(mp_get_value_node(cur_exp_node))));
                                nz = (int) mp_round_unscaled(mp_get_value_number(mp_blue_part(mp_get_value_node(cur_exp_node))));
                                if (nz < 0) {
                                    nz = 1;
                                } else if (nz > 3) {
                                    nz = 3;
                                }
                            }
                        }
                        break;
                    default:
                        break;
                }
                if (mp_aux_bytemap_allocate(mp, index, nx, ny, nz, NULL)) {
                 // mp_print_format(mp, "new bytemap %i: nx %i, ny %i, nz %i", nx, ny, nz);
                } else {
                    mp_warn(mp, "invalid bytemap specification");
                }
            }
            break;
        default:
            /* error */
            break;
    }
}


void mp_bytemap_value(MP mp, mp_node p, int c) /* done */
{
    switch (cur_exp_type) {
        case mp_numeric_type:  /* needed ? */
        case mp_known_type:
            {
                int index = (int) mp_round_unscaled(cur_exp_value_number);
                int x = 0;
                int y = 0;
                int z = 0;
                mp_number r;
                switch (p->type) {
                    case mp_pair_type:
                        if (mp_pair_is_known(mp_get_value_node(p))) {
                            x = (int) mp_round_unscaled(mp_get_value_number(mp_x_part(mp_get_value_node(p))));
                            y = (int) mp_round_unscaled(mp_get_value_number(mp_y_part(mp_get_value_node(p))));
                        }
                        break;
                    case mp_color_type:
                        if (mp_rgb_color_is_known(mp_get_value_node(p))) {
                            x = (int) mp_round_unscaled(mp_get_value_number(mp_red_part(mp_get_value_node(p))));
                            y = (int) mp_round_unscaled(mp_get_value_number(mp_green_part(mp_get_value_node(p))));
                            z = (int) mp_round_unscaled(mp_get_value_number(mp_blue_part(mp_get_value_node(p))));
                        }
                        break;
                    default:
                        mp_bad_unary(mp, c);
                        break;
                }
                mp_new_number(r);
                if (mp_bytemap_valid_data(mp, index)) {
                    mp_aux_bytemap_set_byte(mp, &(mp->bytemaps[index]), &r, bytemap_get_byte(&(mp->bytemaps[index]), x, y, z));
                }
                mp_set_cur_exp_value_number(mp, &r);
                mp_free_number(r);
            }
            break;
        default:
            mp_bad_binary(mp, p, c);
            break;
    }
}




void mp_bytemap_set_options(MP mp) /* no need */
{
    mp_get_x_next(mp);
    mp_scan_primary(mp);
    switch (cur_exp_type) {
        case mp_numeric_type:
        case mp_known_type:
            {
                int index   = (int) mp_round_unscaled(cur_exp_value_number);
                int options = 0;
                if (cur_cmd == mp_to_command) {
                    mp_get_x_next(mp);
                    mp_scan_primary(mp);
                    options = (int) mp_round_unscaled(cur_exp_value_number);
                }
                if (mp_bytemap_valid_data(mp, index)) {
                    /* here posit */
                    mp->bytemaps[index].options = options;
                }
            }
            break;
        default:
            /* error */
            break;
    }
}




void mp_bytemap_reset(MP mp) /* todo */
{
    mp_get_x_next(mp);
    mp_scan_primary(mp);
    switch (cur_exp_type) {
        case mp_numeric_type:
        case mp_known_type:
            {
                int index = (int) mp_round_unscaled(cur_exp_value_number);
                if (mp_bytemap_valid_data(mp, index)) {
                    mp_aux_reset_bytemap(mp, index);
                 // printf("[bitmap: reset, index %i\n", index);
                }
                break;
            }
        default:
          /* error */
          break;
    }
}




/*tex

The various |show| commands are distinguished by modifier fields in the usual way. The value of
|cur_mod| controls the |verbosity| in the |print_exp| routine: if it's |show_code|, complicated
structures are abbreviated, otherwise they aren't.

*/

static void mp_do_show(MP mp)
{
    do {
        mp_value new_expr;
        memset(&new_expr, 0, sizeof(mp_value));
        mp_new_number(new_expr.data.n);
        mp_get_x_next(mp);
        mp_scan_expression(mp);
        mp_print_nl(mp, ">> ");
        mp_print_exp(mp, NULL, 2);
        mp_flush_cur_exp(mp, new_expr);
    } while (cur_cmd == mp_comma_command);
}

static void mp_display_token(MP mp)
{
    mp_print_nl(mp, "> ");
    if (cur_sym == NULL) {
        /*tex
            Show a numeric or string or capsule token.
        */
        switch (cur_cmd) {
            case mp_numeric_command:
                mp_print_number(mp, cur_mod_number);
                break;
            case mp_capsule_command:
                mp_print_capsule(mp, cur_mod_node);
                break;
            default:
                mp_print_format(mp, "%Q", cur_mod_str);
                mp_delete_string_reference(mp, cur_mod_str);
                break;
        }
    } else {
        mp_print_format(mp, "%S = %C", eq_text(cur_sym), cur_cmd, cur_mod);
        if (cur_cmd == mp_defined_macro_command) {
            mp_print_ln(mp);
            mp_show_macro (mp, cur_mod_node, NULL);
        }
        /* this avoids recursion between |show_macro| and |print_cmd_mod| */
    }
}

/*

The following cases of |print_cmd_mod| might arise in connection with |disp_token|, although they
don't necessarily correspond to primitive tokens.

*/

static void mp_do_show_token(MP mp)
{
    do {
        mp_get_t_next(mp);
        mp_display_token(mp);
        mp_get_x_next(mp);
    } while (cur_cmd == mp_comma_command);
}

static void mp_do_show_stats(MP mp)
{
 // if (0) {
 //     mp_print_ln(mp);
 //     mp_print_format(mp,"%l[Memory usage: variables %i, strings %i, pool %i]",
 //         mp->var_used,
 //         mp->strs_in_use,
 //         mp->pool_in_use
 //     );
 //     mp_print_ln(mp);
 // } else {
        int selector = mp->selector;
        mp_normalize_selector(mp);
        mp->run_status(mp);
        mp->selector = selector;
 // }
    mp_get_x_next(mp);
}

/*tex

Here's a recursive procedure that gives an abbreviated account of a variable, for use by
|do_show_var|.

*/

static void mp_display_var(MP mp, mp_node p)
{
    if (p->type == mp_structured_type) {
        /* Descend the structure */
        mp_node q = mp_get_attribute_head(p);
        do {
            mp_display_var(mp, q);
            q = q->link;
        } while (q != mp->end_attr);
        q = mp_get_subscr_head(p);
        while (q->name_type == mp_subscript_operation) {
            mp_display_var(mp, q);
            q = q->link;
        }
    } else if (p->type >= mp_unsuffixed_macro_type) {
        /* Display a variable macro */
        mp_print_nl(mp, "");
        mp_print_variable_name(mp, p);
        if (p->type > mp_unsuffixed_macro_type) {
            mp_print_string(mp, "@#"); /* |suffixed_macro| */
        }
        mp_print_string(mp, "=macro:");
        mp_show_macro(mp, mp_get_value_node(p), NULL);
    } else if (p->type != mp_undefined_type) {
        mp_print_nl(mp, "");
        mp_print_variable_name(mp, p);
        mp_print_char(mp, '=');
        mp_print_exp(mp, p, 0);
    }
}

static void mp_do_show_var(MP mp)
{
    do {
        mp_get_t_next(mp);
        if (cur_sym != NULL && cur_sym_mod == 0 && cur_cmd == mp_tag_command) {
            if (cur_mod != 0 || cur_mod_node != NULL) {
                mp_display_var(mp, cur_mod_node);
                goto DONE;
            }
        }
        mp_display_token(mp);
      DONE:
        mp_get_x_next(mp);
    } while (cur_cmd == mp_comma_command);
}

static void mp_do_show_dependencies(MP mp)
{
    if (mp_number_positive(internal_value(mp_tracing_dependencies_internal))) {
        mp_value_node p = (mp_value_node) mp->dep_head->link;
        if (! p || p == mp->dep_head) {
            mp_print_format(mp, "%l[no dependencies]");
        } else {
            int i = 0;
            while (p != mp->dep_head) {
                int n = mp_count_dependency(mp, (mp_value_node) mp_get_dep_list(p));
                mp_print_format(mp, "%l[dependency %i: node %P, type '%s', ", ++i, p, mp_type_string(p->type));
                if (p->name_type == mp_capsule_operation) {
                    mp_print_string(mp, "capsule");
                } else {
                    mp_print_format(mp, "nametype '%s', serial %i, ", mp_operator_string(p->name_type), mp_get_indep_value(p));
                    mp_print_variable_name(mp, (mp_node) p);
                }
                mp_print_string(mp, n > 1 ? " = ( " : " = ");
                mp_print_dependency(mp, (mp_value_node) mp_get_dep_list(p), p->type);
                mp_print_string(mp, n > 1 ? " )]" : "]");
                p = (mp_value_node) mp_get_dep_list(p);
                while (mp_get_dep_info(p) != NULL) {
                    p = (mp_value_node) p->link;
                }
                p = (mp_value_node) p->link;
            }
        }
    } else {
        mp_value_node p = (mp_value_node) mp->dep_head->link;
        while (p != mp->dep_head) {
            if (mp_interesting(mp, (mp_node) p)) {
                mp_print_nl(mp, "");
                mp_print_format(mp, "type '%s' : ", mp_type_string(p->type));
                mp_print_variable_name(mp, (mp_node) p);
                mp_print_string(mp, " = ");
                mp_print_dependency(mp, (mp_value_node) mp_get_dep_list(p), p->type);
            }
            p = (mp_value_node) mp_get_dep_list(p);
            while (mp_get_dep_info(p) != NULL) {
                p = (mp_value_node) p->link;
            }
            p = (mp_value_node) p->link;
        }
    }
    mp_get_x_next(mp);
}

/*tex

Finally we are ready for the procedure that governs all of the show commands.

*/

void mp_do_show_whatever(MP mp)
{
    if (mp->interaction == mp_error_stop_mode) {
        mp_print_flush_line(mp);
    }
    switch (cur_mod) {
        case mp_show_token_code:
            mp_do_show_token(mp);
            break;
        case mp_show_stats_code:
            mp_do_show_stats(mp);
            break;
        case mp_show_code:
            mp_do_show(mp);
            break;
        case mp_show_var_code:
            mp_do_show_var(mp);
            break;
        case mp_show_dependencies_code:
            mp_do_show_dependencies(mp);
            break;
    }
    if (mp_number_positive(internal_value(mp_showstopping_internal))) {
        const char *hlp = NULL;
        if (mp->interaction < mp_error_stop_mode) {
            --mp->error_count;
        } else {
            hlp = "This isn't an error message; I'm just showing something.";
        }
        if (cur_cmd == mp_semicolon_command) {
            mp_error(mp, "OK", hlp);
        } else {
            mp_back_error(mp, "OK", hlp);
            mp_get_x_next(mp);
        }
    }
}

/* void mp_clear_color(MP mp, void *n)
{
    mp_set_number_to_zero(((mp_shape_node) n)->cyan);
    mp_set_number_to_zero(((mp_shape_node) n)->magenta);
    mp_set_number_to_zero(((mp_shape_node) n)->yellow);
    mp_set_number_to_zero(((mp_shape_node) n)->black);
    mp_color_model(n) = mp_uninitialized_model;
} */

static void complain_invalid_with_list(MP mp, mp_with_codes t)
{
    mp_value new_expr;
    const char *hlp = NULL;
    memset(&new_expr, 0, sizeof(mp_value));
    mp_new_number(new_expr.data.n);
    switch (t) {
        case mp_with_pre_script_code:
        case mp_with_nested_pre_script_code:
            hlp =
                "Next time say 'withprescript <known string expression>'; I'll ignore the bad\n"
                "'with' clause and look for another.";
            break;
        case mp_with_post_script_code:
        case mp_with_nested_post_script_code:
            hlp =
                "Next time say 'withpostscript <known string expression>'; I'll ignore the bad\n"
                "'with' clause and look for another.";
            break;
        case mp_with_stacking_code:
            hlp =
                "Next time say 'withstacking <known numeric expression>'; I'll ignore the bad\n"
                "'with' clause and look for another.";
            break;
        case mp_with_dashed_code:
            hlp =
                "Next time say 'dashed <known picture expression>'; I'll ignore the bad 'with'\n"
                "clause and look for another.";
            break;
        case mp_with_uninitialized_model_code:
            hlp =
                "Next time say 'withcolor <known color expression>'; I'll ignore the bad 'with'\n"
                "clause and look for another.";
            break;
        case mp_with_rgb_model_code:
            hlp =
                "Next time say 'withrgbcolor <known color expression>'; I'll ignore the bad 'with'\n"
                "clause and look for another.";
            break;
        case mp_with_cmyk_model_code:
            hlp =
                "Next time say 'withcmykcolor <known cmykcolor expression>'; I'll ignore the bad\n"
                "'with' clause and look for another.";
            break;
        case mp_with_grey_model_code:
            hlp =
                "Next time say 'withgreyscale <known numeric expression>'; I'll ignore the bad\n"
                " with' clause and look for another.";
            break;
        case mp_with_linecap_code:
            hlp =
                "Next time say 'withlinecap <known numeric expression>'; I'll ignore the bad\n"
                "'with' clause and look for another.";
            break;
        case mp_with_linejoin_code:
            hlp =
                "Next time say 'withlinejoin <known numeric expression>'; I'll ignore the bad\n"
                "'with' clause and look for another.";
            break;
        case mp_with_miterlimit_code:
            hlp =
                "Next time say 'miterlimit <known numeric expression>'; I'll ignore the bad\n"
                "'with' clause and look for another.";
            break;
        case mp_with_bytemap_code:
            hlp =
                "Next time say 'withbytemap <known numeric expression>'; I'll ignore the bad\n"
                "'with' clause and look for another.";
            break;
        case mp_with_maskmap_code:
            hlp =
                "Next time say 'withmaskmap <known numeric expression>'; I'll ignore the bad\n"
                "'with' clause and look for another.";
            break;
        case mp_with_curvature_code:
            hlp =
                "Next time say 'withcurvature <known numeric expression>'; I'll ignore the bad\n"
                "'with' clause and look for another.";
            break;
        case mp_with_accuracy_code:
            hlp =
                "Next time say 'withaccuracy <known numeric expression>'; I'll ignore the bad\n"
                "'with' clause and look for another.";
            break;
        case mp_with_mesh_code:
            hlp =
                "Next time say 'withmesh <known numeric expression>'; I'll ignore the bad\n"
                "'with' clause and look for another.";
            break;
        default:
            hlp =
                "Next time say 'withpen <known pen expression>'; I'll ignore the bad 'with' clause\n"
                "and look for another.";
            break;
    }
    mp_display_error(mp, NULL);
    mp_back_error(mp, "Improper type", hlp);
    mp_get_x_next(mp);
    mp_flush_cur_exp(mp, new_expr);
}

/*tex

    Some properties are applied after scanning all |with*| which means that we can set the same
    property multiple times and only the last one applies. They get applied to all components of
    a picture. However the scripts are accumulating so these get a different treatment. Here we
    also need to be more selective to what it gets applied to because one doesn't always want
    a picture property to be applied to all components.

*/

static mp_string mp_aux_add_pre_script(MP mp, mp_string target)
{
    if (target != NULL) {
        int selector = mp->selector;
        mp_string old = target; /*tex For string cleanup after combining. */
        mp->selector = mp_new_string_selector;
        mp_str_room(mp, (int) (target->len + cur_exp_str->len + 2));
        mp_print_mp_string(mp, cur_exp_str);
        mp_str_room(mp, 1);
        mp_append_char(mp, 13);
        mp_print_mp_string(mp, target);
        target = mp_make_string(mp);
        mp_delete_string_reference(mp, old);
        mp->selector = selector;
    } else {
        target = cur_exp_str;
    }
    mp_add_string_reference(mp, target);
    return target;
}

static mp_string mp_aux_add_post_script(MP mp, mp_string target)
{
    if (target != NULL) {
        int selector = mp->selector;
        mp_string old = target; /*tex For string cleanup after combining. */
        mp->selector = mp_new_string_selector;
        mp_str_room(mp, (int) (target->len + cur_exp_str->len + 2));
        mp_print_mp_string(mp, target);
        mp_str_room(mp, 1);
        mp_append_char(mp, 13);
        mp_print_mp_string(mp, cur_exp_str);
        target = mp_make_string(mp);
        mp_delete_string_reference(mp, old);
        mp->selector = selector;
    } else {
        target = cur_exp_str;
    }
    mp_add_string_reference(mp, target);
    return target;
}

static void mp_scan_with_list(MP mp, mp_node p, mp_node pstop)
{
    mp_node cp = MP_VOID;
    mp_node pp = MP_VOID;
    mp_node dp = MP_VOID;
 // mp_node ap = MP_VOID;
 // mp_node bp = MP_VOID;
    mp_node sp = MP_VOID;
    mp_node spstop = MP_VOID;
    mp_number ml;
    int stacking_set = 0;
    int miterlimit = 0;
    int linecap = -1;
    int linejoin = -1;
    int curvature = -1;
    int accuracy = -1;
    int mesh = -1;
    int bytemap = -1;
    int maskmap = -1;
    while (cur_cmd == mp_with_option_command) {
        /*tex
            |cur_mod| of the |with_option| (should match |cur_type|).
        */
        int t;
      CONTINUE:
        t = cur_mod;
        mp_get_x_next(mp);
        if (t != mp_with_no_model_code && t != mp_with_nothing_code) {
            mp_scan_expression(mp);
        }
        switch (t) {
            case mp_with_uninitialized_model_code :
                switch (cur_exp_type) {
                    case mp_cmykcolor_type:
                    case mp_color_type:
                    case mp_known_type:
                    case mp_boolean_type:
                        {
                            mp_value new_expr;
                            memset(&new_expr, 0, sizeof(mp_value));
                            mp_new_number(new_expr.data.n);
                            if (cp == MP_VOID) {
                                make_cp_a_colored_object(cp, p);
                            }
                            if (cp != NULL) {
                                /*tex Transfer a color from the current expression to object~|cp|. */
                                switch (cur_exp_type) {
                                    case mp_color_type:
                                        {
                                            /*tex Transfer a rgbcolor from the current expression to object~|cp|. */
                                            mp_node q = mp_get_value_node(cur_exp_node);
                                            mp_color_model(cp) = mp_rgb_model;
                                            set_color_val(mp_red_color(cp), mp_get_value_number(mp_red_part(q)));
                                            set_color_val(mp_green_color(cp), mp_get_value_number(mp_green_part(q)));
                                            set_color_val(mp_blue_color(cp), mp_get_value_number(mp_blue_part(q)));
                                            mp_set_number_to_zero(mp_black_color(cp));
                                        }
                                        break;
                                    case mp_cmykcolor_type:
                                        {
                                            /*tex Transfer a cmykcolor from the current expression to object~|cp|. */
                                            mp_node q = mp_get_value_node(cur_exp_node);
                                            mp_color_model(cp) = mp_cmyk_model;
                                            set_color_val(mp_cyan_color(cp), mp_get_value_number(mp_cyan_part(q)));
                                            set_color_val(mp_magenta_color(cp), mp_get_value_number(mp_magenta_part(q)));
                                            set_color_val(mp_yellow_color(cp), mp_get_value_number(mp_yellow_part(q)));
                                            set_color_val(mp_black_color(cp), mp_get_value_number(mp_black_part(q)));
                                        }
                                        break;
                                    case mp_known_type:
                                        {
                                            /*tex Transfer a greyscale from the current expression to object~|cp|. */
                                         // mp_number qq;
                                         // mp_new_number_clone(qq, cur_exp_value_number);
                                            mp_color_model(cp) = mp_grey_model;
                                            mp_set_number_to_zero(mp_cyan_color(cp));
                                            mp_set_number_to_zero(mp_magenta_color(cp));
                                            mp_set_number_to_zero(mp_yellow_color(cp));
                                            set_color_val(mp_grey_color(cp), cur_exp_value_number);
                                         // set_color_val(mp_grey_color(cp), qq);
                                         // mp_free_number(qq);
                                        }
                                        break;
                                    default:
                                        switch (cur_exp_value_boolean) {
                                            case mp_false_operation:
                                                /*tex Transfer a noncolor from the current expression to object~|cp|. */
                                                mp_color_model(cp) = mp_no_model;
                                                break;
                                            case mp_true_operation:
                                                /*tex Transfer no color from the current expression to object~|cp|. */
                                                mp_color_model(cp) = mp_uninitialized_model;
                                                break;
                                            default:
                                                break;
                                        }
                                        mp_set_number_to_zero(mp_cyan_color(cp));
                                        mp_set_number_to_zero(mp_magenta_color(cp));
                                        mp_set_number_to_zero(mp_yellow_color(cp));
                                        mp_set_number_to_zero(mp_black_color(cp));
                                        break;
                                }
                            }
                            mp_flush_cur_exp(mp, new_expr);
                        }
                        break;
                    default:
                        complain_invalid_with_list(mp, t);
                        goto CONTINUE;
                }
                break;
            case mp_with_rgb_model_code:
                if (cur_exp_type != mp_color_type) {
                    complain_invalid_with_list(mp, t);
                    goto CONTINUE;
                } else {
                    mp_value new_expr;
                    memset(&new_expr, 0, sizeof(mp_value));
                    mp_new_number(new_expr.data.n);
                    if (cp == MP_VOID) {
                        make_cp_a_colored_object(cp, p);
                    }
                    if (cp != NULL) {
                        /*tex Transfer a rgbcolor from the current expression to object~|cp|. */
                        mp_node q = mp_get_value_node(cur_exp_node);
                        mp_color_model(cp) = mp_rgb_model;
                        set_color_val(mp_red_color(cp), mp_get_value_number(mp_red_part(q)));
                        set_color_val(mp_green_color(cp), mp_get_value_number(mp_green_part(q)));
                        set_color_val(mp_blue_color(cp), mp_get_value_number(mp_blue_part(q)));
                        mp_set_number_to_zero(mp_black_color(cp));
                    }
                    mp_flush_cur_exp(mp, new_expr);
                }
                break;
            case mp_with_cmyk_model_code:
                if (cur_exp_type != mp_cmykcolor_type) {
                    complain_invalid_with_list(mp, t);
                    goto CONTINUE;
                } else {
                    mp_value new_expr;
                    memset(&new_expr, 0, sizeof(mp_value));
                    mp_new_number(new_expr.data.n);
                    if (cp == MP_VOID) {
                        make_cp_a_colored_object(cp, p);
                    }
                    if (cp != NULL) {
                        /*tex Transfer a cmykcolor from the current expression to object~|cp|. */
                        mp_node q = mp_get_value_node(cur_exp_node);
                        mp_color_model(cp) = mp_cmyk_model;
                        set_color_val(mp_cyan_color(cp), mp_get_value_number(mp_cyan_part(q)));
                        set_color_val(mp_magenta_color(cp), mp_get_value_number(mp_magenta_part(q)));
                        set_color_val(mp_yellow_color(cp), mp_get_value_number(mp_yellow_part(q)));
                        set_color_val(mp_black_color(cp), mp_get_value_number(mp_black_part(q)));
                    }
                    mp_flush_cur_exp(mp, new_expr);
                }
                break;
            case mp_with_grey_model_code:
                if (cur_exp_type != mp_known_type) {
                    complain_invalid_with_list(mp, t);
                    goto CONTINUE;
                } else {
                    mp_value new_expr;
                    memset(&new_expr, 0, sizeof(mp_value));
                    mp_new_number(new_expr.data.n);
                    if (cp == MP_VOID) {
                        make_cp_a_colored_object(cp, p);
                    }
                    if (cp != NULL) {
                        /*tex Transfer a greyscale from the current expression to object~|cp|. */
                     // mp_number qq;
                     // mp_new_number_clone(qq, cur_exp_value_number);
                        mp_color_model(cp) = mp_grey_model;
                        mp_set_number_to_zero(mp_cyan_color(cp));
                        mp_set_number_to_zero(mp_magenta_color(cp));
                        mp_set_number_to_zero(mp_yellow_color(cp));
                        set_color_val(mp_grey_color(cp), cur_exp_value_number);
                     // set_color_val(mp_grey_color(cp), qq);
                     // mp_free_number(qq);
                    }
                    mp_flush_cur_exp(mp, new_expr);
                }
                break;
            case mp_with_no_model_code:
                if (cp == MP_VOID) {
                    make_cp_a_colored_object(cp, p);
                }
                if (cp != NULL) {
                    /*tex Transfer a noncolor from the current expression to object~|cp|. */
                    mp_color_model(cp) = mp_no_model;
                    mp_set_number_to_zero(mp_cyan_color(cp));
                    mp_set_number_to_zero(mp_magenta_color(cp));
                    mp_set_number_to_zero(mp_yellow_color(cp));
                    mp_set_number_to_zero(mp_grey_color(cp));
                }
                break;
            case mp_with_pen_code:
                if (cur_exp_type != mp_pen_type && cur_exp_type != mp_nep_type) {
                    complain_invalid_with_list(mp, t);
                    goto CONTINUE;
                } else {
                    if (pp == MP_VOID) {
                        /*tex Make |pp| an object in list~|p| that needs a pen. */
                        pp = p;
                        while (pp != NULL) {
                            if (mp_has_pen(pp)) {
                                break;
                            } else {
                                pp = pp->link;
                            }
                        }
                    }
                    if (pp != NULL) {
                        switch (pp->type) {
                            case mp_fill_node_type:
                            case mp_stroked_node_type:
                                if (mp_pen_ptr((mp_shape_node) pp) != NULL) {
                                    mp_free_knot_list(mp, mp_pen_ptr((mp_shape_node) pp));
                                }
                                mp_pen_ptr((mp_shape_node) pp) = cur_exp_knot;
                                mp_pen_type((mp_shape_node) pp) = cur_exp_type == mp_nep_type;
                                break;
                            default:
                                break;
                        }
                        cur_exp_type = mp_vacuous_type;
                    }
                }
                break;
            case mp_with_pre_script_code:
            case mp_with_nested_pre_script_code:
                if (cur_exp_type != mp_string_type) {
                    complain_invalid_with_list(mp, t);
                    goto CONTINUE;
                } else if (cur_exp_str->len) {
                    /*tex
                        In this version we always can set scripts so the |mp_has_script|.test is
                        not really needed.
                    */
                    mp_node ap = p;
                 // if (ap == MP_VOID) {
                 //     ap = p;
                 // }
                 // while ((ap != NULL) && (! mp_has_script(ap))) {
                 //     ap = ap->link;
                 // }
                 // if (ap != NULL) {
                 //     mp_pre_script(ap) = mp_aux_add_pre_script(mp, mp_pre_script(ap));
                 //     cur_exp_type = mp_vacuous_type;
                 // }
                    mp_add_string_reference(mp, cur_exp_str);
                    if (ap && mp_has_script(ap)) {
                        mp_pre_script(ap) = mp_aux_add_pre_script(mp, mp_pre_script(ap));
                    }
                    if (t == mp_with_nested_pre_script_code) {
                        if (ap) {
                            ap = ap->link;
                        }
                        while (ap) {
                            if (mp_has_script(ap)) {
                                mp_pre_script(ap) = mp_aux_add_pre_script(mp, mp_pre_script(ap));
                            }
                            ap = ap->link;
                        }
                    }
                    mp_delete_string_reference(mp, cur_exp_str);
                    cur_exp_type = mp_vacuous_type;
                }
                break;
            case mp_with_post_script_code:
            case mp_with_nested_post_script_code:
                if (cur_exp_type != mp_string_type) {
                    complain_invalid_with_list(mp, t);
                    goto CONTINUE;
                } else if (cur_exp_str->len) {
                    mp_node bp = p;
                 // if (bp == MP_VOID) {
                 //     bp = p;
                 // }
                 // while ((bp != NULL) && (! mp_has_script(bp))) {
                 //     bp = bp->link;
                 // }
                 // if (bp != NULL) {
                 //     mp_post_script(ap) = mp_aux_add_post_script(mp, mp_post_script(ap));
                 //     cur_exp_type = mp_vacuous_type;
                 // }
                    mp_add_string_reference(mp, cur_exp_str);
                    if (bp && mp_has_script(bp)) {
                        mp_post_script(bp) = mp_aux_add_post_script(mp, mp_post_script(bp));
                    }
                    if (t == mp_with_nested_post_script_code) {
                        if (bp) {
                            bp = bp->link;
                        }
                        while (bp) {
                            if (mp_has_script(bp)) {
                                mp_post_script(bp) = mp_aux_add_post_script(mp, mp_post_script(bp));
                            }
                            bp = bp->link;
                        }
                    }
                    mp_delete_string_reference(mp, cur_exp_str);
                    cur_exp_type = mp_vacuous_type;
                }
                break;
            case mp_with_stacking_code:
                switch (cur_exp_type) {
                    case mp_known_type:
                        {
                            if (sp == MP_VOID) {
                                sp = p;
                            }
                            if (pp && spstop == MP_VOID) {
                                spstop = pstop;
                            }
                            if (sp != NULL) {
                                mp_stacking(sp) = (int) mp_round_unscaled(cur_exp_value_number);
                            }
                            if (pp && spstop != NULL) {
                                mp_stacking(spstop) = (int) mp_round_unscaled(cur_exp_value_number);
                            }
                            /* free ? */
                            cur_exp_type = mp_vacuous_type;
                            stacking_set = 1;
                        }
                        break;
                    case mp_pair_type:
                        {
                            if (pp && mp_nice_pair(mp, cur_exp_node, cur_exp_type)) {
                                if (sp == MP_VOID) {
                                    sp = p;
                                }
                                if (spstop == MP_VOID) {
                                    spstop = pstop;
                                }
                                if (sp != NULL) {
                                    mp_stacking(sp) = (int) mp_round_unscaled(mp_get_value_number(mp_x_part(mp_get_value_node(cur_exp_node))));
                                }
                                if (spstop != NULL) {
                                    mp_stacking(spstop) = (int) mp_round_unscaled(mp_get_value_number(mp_y_part(mp_get_value_node(cur_exp_node))));
                                }
                                /* free ? */
                                cur_exp_type = mp_vacuous_type;
                                stacking_set = 1;
                            } else {
                                complain_invalid_with_list(mp, t);
                                goto CONTINUE;
                            }
                        }
                        break;
                    default:
                        {
                            complain_invalid_with_list(mp, t);
                            goto CONTINUE;
                        }
                }
                break;
            case mp_with_linecap_code:
                switch (cur_exp_type) {
                    case mp_known_type:
                        {
                            linecap = (int) mp_round_unscaled(cur_exp_value_number);
                            cur_exp_type = mp_vacuous_type;
                            break;
                        }
                    default:
                        {
                            complain_invalid_with_list(mp, t);
                            goto CONTINUE;
                        }
                }
                break;
            case mp_with_linejoin_code:
                switch (cur_exp_type) {
                    case mp_known_type:
                        {
                            linejoin = (int) mp_round_unscaled(cur_exp_value_number);
                            cur_exp_type = mp_vacuous_type;
                            break;
                        }
                    default:
                        {
                            complain_invalid_with_list(mp, t);
                            goto CONTINUE;
                        }
                }
                break;
            case mp_with_miterlimit_code:
                switch (cur_exp_type) {
                    case mp_known_type:
                        {
                            miterlimit = 1;
                            mp_new_number_clone(ml, cur_exp_value_number);
                            cur_exp_type = mp_vacuous_type;
                            break;
                        }
                    default:
                        {
                            complain_invalid_with_list(mp, t);
                            goto CONTINUE;
                        }
                }
                break;
            case mp_with_curvature_code:
                switch (cur_exp_type) {
                    case mp_known_type:
                        {
                            curvature = (int) mp_round_unscaled(cur_exp_value_number);
                            cur_exp_type = mp_vacuous_type;
                            break;
                        }
                    default:
                        {
                            complain_invalid_with_list(mp, t);
                            goto CONTINUE;
                        }
                }
                break;
            case mp_with_accuracy_code:
                switch (cur_exp_type) {
                    case mp_known_type:
                        {
                            /*tex The number of decimals in the backend, zero lets it decide. */
                            accuracy = (int) mp_round_unscaled(cur_exp_value_number);
                            accuracy = accuracy < 0 ? 0 : (accuracy > 9 ? 9 : accuracy);
                            cur_exp_type = mp_vacuous_type;
                            break;
                        }
                    default:
                        {
                            complain_invalid_with_list(mp, t);
                            goto CONTINUE;
                        }
                }
                break;
            case mp_with_mesh_code:
                switch (cur_exp_type) {
                    case mp_known_type:
                        {
                            mesh = (int) mp_round_unscaled(cur_exp_value_number);
                            cur_exp_type = mp_vacuous_type;
                            break;
                        }
                    default:
                        {
                            complain_invalid_with_list(mp, t);
                            goto CONTINUE;
                        }
                }
                break;
            case mp_with_bytemap_code:
                switch (cur_exp_type) {
                    case mp_known_type:
                        {
                            bytemap = (int) mp_round_unscaled(cur_exp_value_number);
                            cur_exp_type = mp_vacuous_type;
                            break;
                        }
                    default:
                        {
                            complain_invalid_with_list(mp, t);
                            goto CONTINUE;
                        }
                }
                break;
            case mp_with_maskmap_code:
                switch (cur_exp_type) {
                    case mp_known_type:
                        {
                            maskmap = (int) mp_round_unscaled(cur_exp_value_number);
                            cur_exp_type = mp_vacuous_type;
                            break;
                        }
                    default:
                        {
                            complain_invalid_with_list(mp, t);
                            goto CONTINUE;
                        }
                }
                break;
            case mp_with_nothing_code:
                /*tex Nicer would be a generic quit scanning expression. */
                continue;
            case mp_with_dashed_code:
                if (cur_exp_type != mp_picture_type) {
                    complain_invalid_with_list(mp, t);
                    goto CONTINUE;
                }
                // fall through
            default:
                if (dp == MP_VOID) {
                    /*tex
                        Make |dp| a stroked node in list~|p|.
                    */
                    dp = p;
                    while (dp != NULL) {
                        if (dp->type == mp_stroked_node_type) {
                            break;
                        } else {
                            dp = dp->link;
                        }
                    }
                }
                if (dp != NULL) {
                    if (mp_dash_ptr(dp) != NULL) {
                        mp_delete_edge_ref(mp, mp_dash_ptr(dp));
                    }
                    mp_dash_ptr(dp) = (mp_node) mp_make_dashes(mp, (mp_edge_header_node) cur_exp_node);
                    mp_set_number_to_unity(((mp_shape_node) dp)->dashscale);
                    cur_exp_type = mp_vacuous_type;
                }
                break;
        }
    }
    /*tex
        Copy the information from objects |cp|, |pp|, and |dp| into the rest of the list. These were
        > MP_VOID tests but can we rely on that one being |1| which is hopefully not some used
        address.
    */
    if (cp != MP_VOID && cp != NULL) {
        /*tex Copy |cp|'s color into the colored objects linked to~|cp|. */
        mp_node q = cp->link;
        while (q != NULL) {
            if (mp_has_color(q)) {
                mp_shape_node q0 = (mp_shape_node) q;
                mp_shape_node cp0 = (mp_shape_node) cp;
                mp_number_clone(q0->red, cp0->red);
                mp_number_clone(q0->green, cp0->green);
                mp_number_clone(q0->blue, cp0->blue);
                mp_number_clone(q0->black, cp0->black);
                mp_color_model(q) = mp_color_model(cp);
            }
            q = q->link;
        }
    }
    if (pp != MP_VOID && pp != NULL) {
        /*tex Copy |mp_pen_ptr(pp)| into stroked and filled nodes linked to |pp|. */
        mp_node q = pp->link;
        while (q != NULL) {
            if (mp_has_pen(q)) {
                switch (q->type) {
                    case mp_fill_node_type:
                    case mp_stroked_node_type:
                        if (mp_pen_ptr((mp_shape_node) q) != NULL) {
                            mp_free_knot_list(mp, mp_pen_ptr((mp_shape_node) q));
                        }
                        mp_pen_ptr((mp_shape_node) q) = mp_copy_pen(mp, mp_pen_ptr((mp_shape_node) pp));
                        break;
                    default:
                        break;
                }
            }
            q = q->link;
        }
    }
    if (dp != MP_VOID && dp != NULL) {
        /*tex Make stroked nodes linked to |dp| refer to |mp_dash_ptr(dp)|. */
        mp_node q = dp->link;
        while (q != NULL) {
            if (q->type == mp_stroked_node_type) {
                if (mp_dash_ptr(q) != NULL) {
                    mp_delete_edge_ref(mp, mp_dash_ptr(q));
                }
                mp_dash_ptr(q) = mp_dash_ptr(dp);
                mp_set_number_to_unity(((mp_shape_node) q)->dashscale);
                if (mp_dash_ptr(q) != NULL) {
                    mp_add_edge_ref(mp, mp_dash_ptr(q));
                }
            }
            q = q->link;
        }
    }
    if (linecap >= 0 && linecap < mp_weird_linecap_code) {
        mp_node q = p;
        while (q != NULL) {
            switch (q->type) {
                case mp_fill_node_type:
                case mp_stroked_node_type:
                    mp_set_linecap(q, linecap);
                    break;
                default:
                    break;
            }
            q = q->link;
        }
    }
    if (linejoin >= 0 && linejoin < mp_weird_linejoin_code) {
        mp_node q = p;
        while (q != NULL) {
            switch (q->type) {
                case mp_fill_node_type:
                case mp_stroked_node_type:
                    mp_set_linejoin(q, linejoin);
                    break;
                default:
                    break;
            }
            q = q->link;
        }
    }
    if (miterlimit) {
        mp_node q = p;
        while (q != NULL) {
            switch (q->type) {
                case mp_fill_node_type:
                case mp_stroked_node_type:
                    mp_number_clone(mp_miterlimit(q), ml);
                    break;
                default:
                    break;
            }
            q = q->link;
        }
        mp_free_number(ml);
    }
    if (curvature >= 0 && curvature < mp_weird_curvature_code) {
        mp_node q = p;
        while (q != NULL) {
            switch (q->type) {
                case mp_fill_node_type:
                case mp_stroked_node_type:
                    mp_set_curvature(q, curvature);
                    break;
                default:
                    break;
            }
            q = q->link;
        }
    }
    if (accuracy >= 0) {
        mp_node q = p;
        while (q != NULL) {
            switch (q->type) {
                case mp_fill_node_type:
                case mp_stroked_node_type:
                    mp_set_accuracy(q, accuracy);
                    break;
                default:
                    break;
            }
            q = q->link;
        }
    }
    if (mesh >= 0) {
        mp_node q = p;
        while (q != NULL) {
            switch (q->type) {
                case mp_fill_node_type:
                case mp_stroked_node_type:
                    mp_set_mesh(q, mesh);
                    break;
                default:
                    break;
            }
            q = q->link;
        }
    }
    if (stacking_set) {
     // if (! pp && sp > MP_VOID) {
     //     mp_node q = sp->link;
     //     while (q != NULL) {
     //         mp_stacking(q) = mp_stacking(sp);
     //         q = q->link;
     //     }
     // }
        mp_node q = p;
        while (q != NULL) {
            mp_stacking(q) = mp_stacking(sp);
            q = q->link;
        }
    }
    if (bytemap >= 0 && mp_bytemap_valid_data(mp, bytemap)) {
        mp_node q = p;
        while (q != NULL) {
            switch (q->type) {
                case mp_fill_node_type:
                case mp_stroked_node_type:
                    mp_set_bytemap(q, bytemap); /* a short */
                    break;
                default:
                    break;
            }
            q = q->link;
        }
    }
    if (maskmap >= 0 && mp_bytemap_valid_data(mp, maskmap)) {
        mp_node q = p;
        while (q != NULL) {
            switch (q->type) {
                case mp_fill_node_type:
                case mp_stroked_node_type:
                    mp_set_maskmap(q, maskmap); /* a short */
                    break;
                default:
                    break;
            }
            q = q->link;
        }
    }
}

/*tex

One of the things we need to do when we've parsed an |addto| or similar command is find the header of
a supposed |picture| variable, given a token list for that variable. Since the edge structure is
about to be updated, we use |private_edges| to make sure that this is possible.

*/


/*tex

The following function parses the beginning of an |addto| or |clip| command: it expects a variable
name followed by a token with |cur_cmd = sep| and then an expression. The function returns the token
list for the variable and stores the command modifier for the separator token in the global variable
|last_add_type|. We must be careful because this variable might get overwritten any time we call
|get_x_next|.

*/

static mp_node mp_start_draw_cmd(MP mp, int sep)
{
    mp_node lhv = NULL; /*tex variable to add to left */
    int add_type = 0;   /*tex value to be returned in |last_add_type| */
    mp_get_x_next(mp);
    mp->var_flag = sep;
    mp_scan_primary(mp);
    if (cur_exp_type != mp_token_list_type) {
        /*tex
            Abandon edges command because there's no variable.
        */
        mp_value new_expr;
        memset(&new_expr, 0, sizeof(mp_value));
        mp_new_number(new_expr.data.n);
        mp_display_error(mp, NULL);
        mp_back_error(
            mp,
            "Not a suitable variable",
            "At this point I needed to see the name of a picture variable. (Or perhaps you\n"
            "have indeed presented me with one; I might have missed it, if it wasn't followed\n"
            "by the proper token.) So I'll not change anything just now.\n"
        );
        mp_get_x_next(mp);
        mp_flush_cur_exp(mp, new_expr);
    } else {
        lhv = cur_exp_node;
        add_type = (int) cur_mod;
        cur_exp_type = mp_vacuous_type;
        mp_get_x_next(mp);
        mp_scan_expression(mp);
    }
    mp->last_add_type = add_type;
    return lhv;
}

/*tex

Here is an example of how to use |start_draw_cmd|.

*/

void mp_do_bounds(MP mp)
{
    mp_edge_header_node lhe;
    int c = cur_cmd;
    int m = cur_mod;
    /*tex Variable on left, the corresponding edge structure. */
    mp_node lhv = mp_start_draw_cmd(mp, mp_to_command);
    if (lhv != NULL) {
        mp_value new_expr;
        memset(&new_expr, 0, sizeof(mp_value));
        lhe = mp_find_edges_var(mp, lhv);
        if (lhe == NULL) {
            mp_new_number(new_expr.data.n);
            mp_flush_cur_exp(mp, new_expr);
        } else if (cur_exp_type != mp_path_type) {
            mp_new_number(new_expr.data.n);
            mp_formatted_back_error(mp, "This expression should have specified a known path. So I'll not change anything\n"
                "just now.", "Improper '%s'", mp_cmd_mod_string(mp, c, m));
;
            mp_get_x_next(mp);
            mp_flush_cur_exp(mp, new_expr);
        } else if (mp_left_type(cur_exp_knot) == mp_endpoint_knot) {
         /* mp_display_error(mp, NULL); */ /* why not here, now just a message */
            mp_back_error(
                mp,
                "Not a cycle",
                "That contour should have ended with '..cycle' or '&cycle'. So I'll not change\n"
                "anything just now."
            );
            mp_get_x_next(mp);
        } else {
            /*t x
                Make |cur_exp| into a |setbounds| or clipping path and add it to |lhe|.
            */
            mp_node p = mp_new_bounds_node(mp, cur_exp_knot, (int) m);
            mp_node pp;
            int mm = 0;
            switch (m) {
                case mp_start_clip_node_type  : mm = mp_stop_clip_node_type; break;
                case mp_start_group_node_type : mm = mp_stop_group_node_type; break;
                case mp_start_bounds_node_type: mm = mp_stop_bounds_node_type; break;
            }
            pp = mp_new_bounds_node(mp, NULL, mm);
            mp_scan_with_list(mp, p, pp);
            p->link = mp_edge_list(lhe)->link;
            mp_edge_list(lhe)->link = p;
            if (mp_obj_tail(lhe) == mp_edge_list(lhe)) {
                mp_obj_tail(lhe) = p;
            }
            mp_obj_tail(lhe)->link = pp;
            mp_obj_tail(lhe) = pp;
            mp_init_bbox(mp, lhe);
        }
    }
}

/*tex

The |do_add_to| procedure is a little like |do_clip| but there are a lot more cases to deal with.

*/

void mp_do_add_to(MP mp)
{
    mp_node lhv = mp_start_draw_cmd(mp, mp_thing_to_add_command);
    if (lhv != NULL) {
        mp_edge_header_node lhe;  /*tex variable on left, the corresponding edge structure */
        mp_node p;                /*tex the graphical object or list for |scan_with_list| to update */
        mp_edge_header_node e;    /*tex an edge structure to be merged */
        int add_type = mp->last_add_type; /* |also_code|, |contour_code|, or |double_path_code| */
        if (add_type == mp_add_also_code) {
            /*tex
                Make sure the current expression is a suitable picture and set |e| and |p|
                appropriately. Setting |p:=NULL| causes the $\langle$with list$\rangle$ to be
                ignored; setting |e:=NULL| prevents anything from being added to |lhe|.
            */
            p = NULL;
            e = NULL;
            if (cur_exp_type != mp_picture_type) {
                mp_value new_expr;
                memset(&new_expr, 0, sizeof(mp_value));
                mp_new_number(new_expr.data.n);
                mp_display_error(mp, NULL);
                mp_back_error(
                    mp,
                    "Improper 'addto'",
                    "This expression should have specified a known picture. So I'll not change\n"
                    "anything just now."
                );
                mp_get_x_next(mp);
                mp_flush_cur_exp(mp, new_expr);
            } else {
                e = mp_private_edges(mp, (mp_edge_header_node) cur_exp_node);
                cur_exp_type = mp_vacuous_type;
                p = mp_edge_list(e)->link;
            }
        } else {
            /*tex
                Create a graphical object |p| based on |add_type| and the current expression. In
                this case |add_type <> also_code| so setting |p := NULL| suppresses future attempts
                to add to the edge structure.
            */
            e = NULL;
            p = NULL;
            if (cur_exp_type == mp_pair_type) {
                mp_pair_to_path(mp);
            }
            if (cur_exp_type != mp_path_type) {
                mp_value new_expr;
                memset(&new_expr, 0, sizeof(mp_value));
                mp_new_number(new_expr.data.n);
                mp_display_error(mp, NULL);
                mp_back_error(
                    mp,
                    "Improper 'addto'",
                    "This expression should have specified a known path. So I'll not change anything\n"
                    "just now."
                );
                mp_get_x_next(mp);
                mp_flush_cur_exp(mp, new_expr);
            } else if (add_type != mp_add_contour_code) {
                p = mp_new_shape_node(mp, cur_exp_knot, mp_stroked_node_type);
                cur_exp_type = mp_vacuous_type;
            } else if (mp_left_type(cur_exp_knot) == mp_endpoint_knot) {
                mp_back_error(
                    mp,
                    "Not a cycle",
                    "That contour should have ended with '.. cycle' or '& cycle'. So I'll not change\n"
                    "anything just now."
                );
                mp_get_x_next(mp);
            } else {
                p = mp_new_shape_node(mp, cur_exp_knot, mp_fill_node_type);
                cur_exp_type = mp_vacuous_type;
            }
        }
        mp_scan_with_list(mp, p, NULL);
        /*tex
            Use |p|, |e|, and |add_type| to augment |lhv| as requested.
        */
        lhe = mp_find_edges_var(mp, lhv);
        if (lhe == NULL) {
            if ((e == NULL) && (p != NULL)) {
                e = mp_free_graphic_object(mp, p);
            }
            if (e != NULL) {
                mp_delete_edge_ref(mp, e);
            }
        } else if (add_type == mp_add_also_code) {
            if (e != NULL) {
                /*tex
                    Merge |e| into |lhe| and delete |e|.
                */
                if (mp_edge_list(e)->link != NULL) {
                    mp_obj_tail(lhe)->link = mp_edge_list(e)->link;
                    mp_obj_tail(lhe) = mp_obj_tail(e);
                    mp_obj_tail(e) = mp_edge_list(e);
                    mp_edge_list(e)->link = NULL;
                    mp_flush_dash_list(mp, lhe);
                }
                mp_free_edges(mp, e);
            }
        } else if (p != NULL) {
            mp_obj_tail(lhe)->link = p;
            mp_obj_tail(lhe) = p;
            if (add_type == mp_add_double_path_code) {
                if (mp_pen_ptr((mp_shape_node) p) == NULL) {
                    mp_pen_ptr((mp_shape_node) p) = mp_get_pen_circle(mp, &mp_zero_t);
//printf("both\n");
                } else {
//printf("fill\n");
                }
            } else {
//printf("outline\n");
            }
        }
    }
}

void mp_do_ship_out(MP mp)
{
    mp_value new_expr;
    memset(&new_expr, 0, sizeof(mp_value));
    mp_new_number(new_expr.data.n);
    mp_set_number_to_zero(new_expr.data.n);
    mp_get_x_next(mp);
    mp_scan_expression(mp);
    if (cur_exp_type != mp_picture_type) {
        mp_display_error(mp, NULL);
        mp_back_error(mp, "Not a known picture", "I can only output known pictures.");
        mp_get_x_next(mp);
        mp_flush_cur_exp(mp, new_expr);
    } else {
        mp_ship_out(mp, cur_exp_node);
        mp_flush_cur_exp(mp, new_expr);
    }
}

void mp_do_message(MP mp)
{
    mp_value new_expr;
    int m = cur_mod; /* the type of message */
    memset(&new_expr, 0, sizeof(mp_value));
    mp_new_number(new_expr.data.n);
    mp_get_x_next(mp);
    mp_scan_expression(mp);
    if (cur_exp_type != mp_string_type) {
        mp_display_error(mp, NULL);
        mp_back_error(mp, "Not a string", "A message should be a known string expression.");
        mp_get_x_next(mp); /* undo backup */
    } else {
        switch (m) {
            case mp_normal_message_code:
                mp_print_format(mp, "%l\n%S", cur_exp_str);
                break;
            case mp_error_message_code:
                /*tex
                    Print string |cur_exp| as an error message.
                */
                {
                    char msg[256];
                    snprintf(msg, 256, "%s", mp_str(mp, cur_exp_str));
                    if (mp->error_help != NULL) {
                        mp_back_error(mp, msg, NULL);
                    } else if (mp->long_help_seen) {
                        mp_back_error(mp, msg, "(That was another 'errmessage'.)");
                    } else {
                        if (mp->interaction < mp_error_stop_mode) {
                            mp->long_help_seen = 1;
                        }
                        mp_back_error(
                            mp,
                            msg,
                            "This error message was generated by an 'errmessage' command, so I can't give any\n"
                            "explicit help. Pretend that you're Miss Marple: Examine all clues, and deduce the\n"
                            "truth by inspired guesses."
                        );
                    }
                    mp_get_x_next(mp);
                }
                break;
            case mp_error_help_code:
                /*tex
                    Save string |cur_exp| as the |err_help|.
                */
                if (mp->error_help != NULL) {
                    mp_delete_string_reference(mp, mp->error_help);
                } if (cur_exp_str->len == 0) {
                    mp->error_help = NULL;
                } else {
                    mp->error_help = cur_exp_str;
                    mp_add_string_reference(mp, mp->error_help);
                }
                break;
        }
    }
    mp_set_number_to_zero(new_expr.data.n);
    mp_flush_cur_exp(mp, new_expr);
}

/*tex

The global variable |err_help| is zero when the user has most recently given an empty help string, or
if none has ever been given.If |errmessage| occurs often in |mp_scroll_mode|, without user-defined
|errhelp|, we don't want to give a long help message each time. So we give a verbose explanation only
once.

*/

void mp_do_write(MP mp)
{
    mp_value new_expr;
    memset(&new_expr, 0, sizeof(mp_value));
    mp_new_number(new_expr.data.n);
    mp_get_x_next(mp);
    mp_scan_expression(mp);
    if (cur_exp_type != mp_string_type) {
        mp_display_error(mp, NULL);
        mp_back_error(mp, "Not a string", "The text to be written should be a known string expression");
        mp_get_x_next(mp); /* undo backup */
    } else if (cur_cmd != mp_to_command) {
        mp_back_error(mp, "Missing 'to' clause", "A write command should end with 'to <filename>'");
        mp_get_x_next(mp); /* undo backup */
    } else {
        mp_string t = cur_exp_str; /*tex The line of text to be written. */
        cur_exp_type = mp_vacuous_type;
        mp_get_x_next(mp);
        mp_scan_expression(mp);
        if (cur_exp_type != mp_string_type) {
            mp_display_error(mp, NULL);
            mp_back_error(mp, "Not a string", "I can't write to that file name. It isn't a known string");
            mp_get_x_next(mp); /* undo backup */
        } else {
            mp_do_write_string(mp, t);
        }
    }
    mp_set_number_to_zero(new_expr.data.n);
    mp_flush_cur_exp(mp, new_expr);
}

static void mp_do_write_string(MP mp, mp_string t)
{
    char *fn = mp_str(mp, cur_exp_str);
    int n = mp->n_of_write_files;
    int n0 = mp->n_of_write_files;
    while (mp_strcmp(fn, mp->write_filenames[n]) != 0) {
        if (n == 0) {
            /*tex Bottom reached. */
            if (n0 == mp->n_of_write_files) {
                if (mp->n_of_write_files < mp->max_write_files) {
                    ++mp->n_of_write_files;
                } else {
                    int l = mp->max_write_files + (mp->max_write_files / 4);
                    void **wr_file = mp_memory_allocate((size_t) (l + 1) * sizeof(void *));
                    char **wr_fname = mp_memory_allocate((size_t) (l + 1) * sizeof(char *));
                    for (int k = 0; k <= l; k++) {
                        if (k <= mp->max_write_files) {
                            wr_file[k] = mp->write_filehandles[k];
                            wr_fname[k] = mp->write_filenames[k];
                        } else {
                            wr_file[k] = 0;
                            wr_fname[k] = NULL;
                        }
                    }
                    mp_memory_free(mp->write_filehandles);
                    mp_memory_free(mp->write_filenames);
                    mp->max_write_files = l;
                    mp->write_filehandles = wr_file;
                    mp->write_filenames = wr_fname;
                }
            }
            n = n0;
            mp_open_write_file(mp, fn, n);
        } else {
            --n;
            if (mp->write_filenames[n] == NULL) {
                n0 = n;
            }
        }
    }
    if (mp_str_vs_str(mp, t, mp->eof_line) == 0) {
        if (mp->write_filenames[n]) {
            (mp->close_file)(mp, mp->write_filehandles[n]);
            mp_memory_free(mp->write_filenames[n]);
            mp->write_filenames[n] = NULL;
            if (n == mp->n_of_write_files - 1) {
                mp->n_of_write_files = n;
            }
        } else {
        }
    } else if (mp->write_filenames[n]) {
        int selector = mp->selector;
        mp->selector = n + mp_first_file_selector;
        mp_print_format(mp, "%S\n", t);
        mp->selector = selector;
    } else {
        /* error */
    }
}

/*tex

The code here comes from the psout.w file and is part of the stipped down library for \LUAMETATEX.
There is no backend code in this subset. For that you need the official \METAPOST\ distribution. One
way of making a stand alone image is to wrap the code in a small \CONTEXT\ file and process it to
\PDF, which then can be converted to another image format. You can blame me for errors.

*/







mp_shape_object_node mp_new_shape_object_node(MP mp)
{
    mp_shape_object_node p = mp->memory_pool[mp_shape_object_pool].list;
    mp->memory_pool[mp_shape_object_pool].used++;
    if (mp->memory_pool[mp_shape_object_pool].used > mp->memory_pool[mp_shape_object_pool].max) {
        mp->memory_pool[mp_shape_object_pool].max = mp->memory_pool[mp_shape_object_pool].used;
    }
    if (p) {
        mp->memory_pool[mp_shape_object_pool].list = p->link;
        mp->memory_pool[mp_shape_object_pool].pool--;
    } else {
        p = mp_memory_allocate(sizeof(mp_shape_object));
    }
    p->link = NULL;
    return p;
}


void mp_flush_shape_object_pool(MP mp)
{
    mp_shape_object_node p = mp->memory_pool[mp_shape_object_pool].list;
    while (p) {
        mp_shape_object_node n = (mp_shape_object_node) p->link;
        mp_memory_free(p);
        p = n;
    }
}

mp_start_object_node mp_new_start_object_node(MP mp)
{
    mp_start_object_node p = mp->memory_pool[mp_start_object_pool].list;
    mp->memory_pool[mp_start_object_pool].used++;
    if (mp->memory_pool[mp_start_object_pool].used > mp->memory_pool[mp_start_object_pool].max) {
        mp->memory_pool[mp_start_object_pool].max = mp->memory_pool[mp_start_object_pool].used;
    }
    if (p) {
        mp->memory_pool[mp_start_object_pool].list = p->link;
        mp->memory_pool[mp_start_object_pool].pool--;
    } else {
        p = mp_memory_allocate(sizeof(mp_start_object));
//        p->type = mp_edge_node_type;
    }
    p->link = NULL;
    return p;
}


void mp_flush_start_object_pool(MP mp)
{
    mp_start_object_node p = mp->memory_pool[mp_start_object_pool].list;
    while (p) {
        mp_start_object_node n = (mp_start_object_node) p->link;
        mp_memory_free(p);
        p = n;
    }
}

mp_stop_object_node mp_new_stop_object_node(MP mp)
{
    mp_stop_object_node p = mp->memory_pool[mp_stop_object_pool].list;
    mp->memory_pool[mp_stop_object_pool].used++;
    if (mp->memory_pool[mp_stop_object_pool].used > mp->memory_pool[mp_stop_object_pool].max) {
        mp->memory_pool[mp_stop_object_pool].max = mp->memory_pool[mp_stop_object_pool].used;
    }
    if (p) {
        mp->memory_pool[mp_stop_object_pool].list = p->link;
        mp->memory_pool[mp_stop_object_pool].pool--;
    } else {
        p = mp_memory_allocate(sizeof(mp_stop_object));
//        p->type = mp_edge_node_type;
    }
    p->link = NULL;
    return p;
}


void mp_flush_stop_object_pool(MP mp)
{
    mp_stop_object_node p = mp->memory_pool[mp_stop_object_pool].list;
    while (p) {
        mp_stop_object_node n = (mp_stop_object_node) p->link;
        mp_memory_free(p);
        p = n;
    }
}



/*tex

    The |export_path| routine makes a clone of a given path and converts the |value|s therein to
    |double|s.

*/

/*tex

    Just before |ship_out|, knot lists are exported for printing. The |export_knot_list| routine
    therefore also makes a clone of a given path. If we want to export a knot node, we can say
    |export_knot|:

*/

mp_knot_object_node mp_new_knot_object_node(MP mp)
{
    mp_knot_object_node p = mp->memory_pool[mp_knot_object_pool].list;
    mp->memory_pool[mp_knot_object_pool].used++;
    if (mp->memory_pool[mp_knot_object_pool].used > mp->memory_pool[mp_knot_object_pool].max) {
        mp->memory_pool[mp_knot_object_pool].max = mp->memory_pool[mp_knot_object_pool].used;
    }
    if (p) {
        mp->memory_pool[mp_knot_object_pool].list = p->link;
        mp->memory_pool[mp_knot_object_pool].pool--;
    } else {
        p = mp_memory_allocate(sizeof(mp_knot_object));
    }
    p->link = NULL;
    return p;
}


void mp_flush_knot_object_pool(MP mp)
{
    mp_knot_object_node p = mp->memory_pool[mp_knot_object_pool].list;
    while (p) {
        mp_knot_object_node n = (mp_knot_object_node) p->link;
        mp_memory_free(p);
        p = n;
    }
}





/*tex
    Here we use the fact that |mp_get_dash_list(hh)=mp_link(hh)|.|h| is an edge structure.
*/







/*tex This function is now nearly trivial. */

static void mp_ship_out(MP mp, mp_node h) {
    (mp->shipout_backend)(mp, h);
}

/*tex We keep the template as comment: */

static void mp_shipout_backend(MP mp, void *voidh)
{
    (void) mp;
    (void) voidh;
}

/*tex

Some extensions

Get a numeric value from \MP\ is not easy. We have to consider the macro and the loops, as also the
internal type (this is a first attempt, and more work is needed). If we are inside a |for| loop, then
the global |loop_ptr| is not null and the other loops eventually nested are available by mean of
|loop_ptr->link|. The current numeric value is stored in |old_value|.

This is a lightweight version, one that also omits the quotes around strings. When we scan we check
the type anyway. We don't really have a list either. So we only serialize symbolic names, strings and
single tokens.

*/

void mp_scan_symbol_value(MP mp, int keep, char **s, int expand)
{
    if (expand) {
        mp_get_x_next(mp);
    } else {
        mp_get_next(mp);
    }
    if (keep) {
        mp_back_input(mp);
    }
    if (cur_sym == NULL && (cur_sym_mod == 0 || cur_sym_mod == mp_normal_operation)) {
        *s = NULL;
    } else {
        unsigned char *r = NULL;
        mp_node p = mp_new_symbolic_node(mp);
        mp_set_sym_sym(p, cur_sym);
        p->name_type = cur_sym_mod;
        if (p->type == mp_symbol_node_type) {
            mp_symbol sr = mp_get_sym_sym(p);
            mp_string rr = eq_text(sr);
            if (rr && rr->str) {
                r = rr->str;
            }
        } else if (p->name_type == mp_token_operation) {
            if (p->type == mp_string_type) {
                r = mp_get_value_str(p)->str;
            }
        }
        mp_free_symbolic_node(mp, p);
        if (r) {
            *s = (char *) mp_strdup((char *) r);
        } else {
            *s = NULL;
        }
    }
}

void mp_scan_property_value(MP mp, int keep, int *kind, char **str, int *property, int *detail)
{
    mp_symbol entry;
    mp_get_symbol(mp);
    entry = cur_sym;
    if (entry) {
        mp_node node = entry->type == mp_tag_command ? entry->v.data.node : NULL;
        *kind = entry->type;
        *str = (char *) mp_strdup((char *) entry->text->str);
        *property = entry->property;
        if (node) {
            *detail = node->type;
        } else {
            *detail = 0;
        }
        if (keep) {
            mp_back_input(mp);
        }
    }
}

void mp_scan_next_value(MP mp, int keep, int *token, int *mode, int *kind)
{
    mp_get_next(mp);
    if (keep) {
        mp_back_input(mp);
    }
    *token = cur_cmd;
    *mode = cur_mod;
    *kind = cur_exp_type;
}

void mp_scan_expr_value(MP mp, int keep, int *kind)
{
    mp_get_next(mp);
    mp_scan_primary(mp);
    *kind = cur_exp_type;
    if (keep) {
        mp_back_input(mp);
        mp_back_expr(mp);
    }
}

void mp_scan_token_value(MP mp, int keep, int *token, int *mode, int *kind)
{
    mp_get_x_next(mp);
    if (keep) {
        mp_back_input(mp);
    }
    *token = cur_cmd;
    *mode = cur_mod;
    *kind = cur_exp_type;
}

int mp_skip_token_value(MP mp, int token)
{
    mp_get_x_next(mp);
    if (token == cur_cmd) {
        return 1;
    } else {
        mp_back_input(mp);
        return 0;
    }
}

static void mp_scan_something(MP mp, int primary)
{
    mp_get_x_next(mp);
    switch (primary) {
     // case mp_expression_scan_code:
     //     mp_scan_expression(mp);
     //     break;
        case mp_primary_scan_code:
            mp_scan_primary(mp);
            break;
        case mp_secondary_scan_code:
            mp_scan_secondary(mp);
            break;
        case mp_tertiary_scan_code:
            mp_scan_tertiary(mp);
            break;
        default:
            mp_scan_expression(mp);
            break;
    }
}

void mp_scan_numeric_value(MP mp, int primary, double *d)
{
    mp_scan_something(mp, primary);
    if (cur_exp_type != mp_known_type) {
        mp_back_input(mp); /* hm */
    } else {
        mp_back_input(mp); /* hm */
        *d = mp_number_to_double(cur_exp_value_number);
    }
}


void mp_scan_pair_value(MP mp, int primary, double *x, double *y)
{
    mp_scan_something(mp, primary);
    if (cur_exp_type != mp_pair_type) {
        mp_back_input(mp); /* hm */
    } else {
        mp_node p ;
        mp_back_input(mp); /* hm */
        p = mp_get_value_node(cur_exp_node);
        mp_set_double_value(mp, x, mp_x_part(p));
        mp_set_double_value(mp, y, mp_y_part(p));
    }
}

void mp_scan_color_value(MP mp, int primary, double *r, double *g, double *b)
{
    mp_scan_something(mp, primary);
    if (cur_exp_type != mp_color_type) {
        mp_back_input(mp); /* hm */
    } else {
        mp_node p ;
        mp_back_input(mp); /* hm */
        p = mp_get_value_node(cur_exp_node);
        mp_set_double_value(mp, r, mp_red_part(p));
        mp_set_double_value(mp, g, mp_green_part(p));
        mp_set_double_value(mp, b, mp_blue_part(p));
    }
}

void mp_scan_cmykcolor_value(MP mp, int primary, double *c, double *m, double *y, double *k)
{
    mp_scan_something(mp, primary);
    if (cur_exp_type != mp_cmykcolor_type) {
        mp_back_input(mp); /* hm */
    } else {
        mp_node p ;
        mp_back_input(mp); /* hm */
        p = mp_get_value_node(cur_exp_node);
        mp_set_double_value(mp, c, mp_cyan_part(p));
        mp_set_double_value(mp, m, mp_magenta_part(p));
        mp_set_double_value(mp, y, mp_yellow_part(p));
        mp_set_double_value(mp, k, mp_black_part(p));
    }
}

void mp_scan_transform_value(MP mp, int primary, double *x, double *y, double *xx, double *xy, double *yx, double *yy)
{
    mp_scan_something(mp, primary);
    if (cur_exp_type != mp_transform_type) {
        mp_back_input(mp); /* hm */
    } else {
        mp_node p ;
        mp_back_input(mp); /* hm */
        p = mp_get_value_node(cur_exp_node);
        mp_set_double_value(mp, x, mp_x_part(p));
        mp_set_double_value(mp, y, mp_y_part(p));
        mp_set_double_value(mp, xx, mp_xx_part(p));
        mp_set_double_value(mp, xy, mp_xy_part(p));
        mp_set_double_value(mp, yx, mp_yx_part(p));
        mp_set_double_value(mp, yy, mp_yy_part(p));
    }
}

void mp_scan_path_value(MP mp, int primary, mp_knot *k)
{
    mp_scan_something(mp, primary);
    if (cur_exp_type != mp_path_type && cur_exp_type != mp_pen_type) {
        mp_back_input(mp); /* hm */
    } else {
        mp_back_input(mp); /* hm */
        *k = cur_exp_knot;
    }
}

void mp_scan_boolean_value(MP mp, int primary, int *b)
{
    mp_scan_something(mp, primary);
    if (cur_exp_type != mp_boolean_type) {
        mp_back_input(mp); /* hm */
    } else {
        mp_back_input(mp); /* hm */
        *b = cur_exp_value_boolean == mp_true_operation ? 1 : 0 ;
    }
}

int mp_scan_string_value(MP mp, int primary, char **s, size_t *l)
{
    mp_scan_something(mp, primary);
    if (cur_exp_type != mp_string_type) {
        mp_back_input(mp);
        *s = NULL;
        *l = 0;
        return 0;
    } else {
        mp_back_input(mp);
        *s = (char *) cur_exp_str->str;
        *l = cur_exp_str->len;
        return 1;
    }
}

void mp_push_numeric_value(MP mp, double n)
{
    mp_number m;
    mp_new_number_from_double(mp, m, n);
    cur_exp_type = mp_known_type;
    mp_set_cur_exp_value_number(mp, &m);
    mp_back_expr(mp);
}

void mp_push_integer_value(MP mp, int i)
{
    mp_number m;
    mp_new_number(m);
    mp_set_number_from_int(m, i);
    cur_exp_type = mp_known_type;
    mp_set_cur_exp_value_number(mp, &m);
    mp_back_expr(mp);
}

void mp_push_boolean_value(MP mp, int b)
{
    cur_exp_type = mp_boolean_type;
    mp_set_cur_exp_value_boolean(mp, b ? mp_true_operation : mp_false_operation);
    mp_back_expr(mp);
}

void mp_push_string_value(MP mp, const char *s, int l)
{
    cur_exp_type = mp_string_type;
    mp_set_cur_exp_str(mp, mp_return_string_length(mp, (char *) s, l));
    mp_back_expr(mp);
}

void mp_push_pair_value(MP mp, double x, double y)
{
    /*
    mp_value new_expr;
    */
    mp_number px, py;
    mp_node p = mp_new_value_node(mp);
    mp_node v;
    mp_init_pair_node(mp, p);
    v = mp_get_value_node(p);
    mp_new_number_from_double(mp, px, x);
    mp_new_number_from_double(mp, py, y);
    mp_x_part(v)->type = mp_known_type;
    mp_y_part(v)->type = mp_known_type;
    mp_set_value_number(mp_x_part(v), px);
    mp_set_value_number(mp_y_part(v), py);
    mp_free_number(px);
    mp_free_number(py);
    /*
    memset(&new_expr, 0, sizeof(mp_value));
    mp_new_number(new_expr.data.n);
    new_expr.type = p->type;
    new_expr.data.node = p;
    mp_flush_cur_exp(mp, new_expr);
    cur_exp_type = mp_pair_type;
    p->name_type = mp_capsule_operation;
    */
    p->name_type = mp_capsule_operation;
    cur_exp_type = mp_pair_type;
    mp_set_cur_exp_node(mp, p);
    mp_back_expr(mp);
}

void mp_push_color_value(MP mp, double r, double g, double b)
{
    mp_number pr, pg, pb;
    mp_node p = mp_new_value_node(mp);
    mp_node v;
    mp_init_color_node(mp, p, mp_color_type);
    v = mp_get_value_node(p);
    mp_new_number_from_double(mp, pr, r);
    mp_new_number_from_double(mp, pg, g);
    mp_new_number_from_double(mp, pb, b);
    mp_red_part  (v)->type = mp_known_type;
    mp_green_part(v)->type = mp_known_type;
    mp_blue_part (v)->type = mp_known_type;
    mp_set_value_number(mp_red_part  (v), pr);
    mp_set_value_number(mp_green_part(v), pg);
    mp_set_value_number(mp_blue_part (v), pb);
    mp_free_number(pr);
    mp_free_number(pg);
    mp_free_number(pb);
    p->name_type = mp_capsule_operation;
    cur_exp_type = mp_color_type;
    mp_set_cur_exp_node(mp, p);
    mp_back_expr(mp);
}

void mp_push_cmykcolor_value(MP mp, double c, double m, double y, double k)
{
    mp_number pc, pm, py, pk;
    mp_node p = mp_new_value_node(mp);
    mp_node v;
    mp_init_color_node(mp, p, mp_cmykcolor_type);
    v = mp_get_value_node(p);
    mp_new_number_from_double(mp, pc, c);
    mp_new_number_from_double(mp, pm, m);
    mp_new_number_from_double(mp, py, y);
    mp_new_number_from_double(mp, pk, k);
    mp_cyan_part   (v)->type = mp_known_type;
    mp_magenta_part(v)->type = mp_known_type;
    mp_yellow_part (v)->type = mp_known_type;
    mp_black_part  (v)->type = mp_known_type;
    mp_set_value_number(mp_cyan_part   (v), pc);
    mp_set_value_number(mp_magenta_part(v), pm);
    mp_set_value_number(mp_yellow_part (v), py);
    mp_set_value_number(mp_black_part  (v), pk);
    mp_free_number(pc);
    mp_free_number(pm);
    mp_free_number(py);
    mp_free_number(pk);
    p->name_type = mp_capsule_operation;
    cur_exp_type = mp_cmykcolor_type;
    mp_set_cur_exp_node(mp, p);
    mp_back_expr(mp);
}

void mp_push_transform_value(MP mp, double x, double y, double xx, double xy, double yx, double yy)
{
    mp_number px, py, pxx, pxy, pyx, pyy ;
    mp_node p = mp_new_value_node(mp);
    mp_node v;
    mp_init_transform_node(mp, p);
    v = mp_get_value_node(p);
    mp_new_number_from_double(mp, px, x);
    mp_new_number_from_double(mp, py, y);
    mp_new_number_from_double(mp, pxx, xx);
    mp_new_number_from_double(mp, pxy, xy);
    mp_new_number_from_double(mp, pyx, yx);
    mp_new_number_from_double(mp, pyy, yy);
    mp_x_part (v)->type = mp_known_type;
    mp_y_part (v)->type = mp_known_type;
    mp_xx_part(v)->type = mp_known_type;
    mp_xy_part(v)->type = mp_known_type;
    mp_yx_part(v)->type = mp_known_type;
    mp_yy_part(v)->type = mp_known_type;
    mp_set_value_number(mp_x_part (v), px);
    mp_set_value_number(mp_y_part (v), py);
    mp_set_value_number(mp_xx_part(v), pxx);
    mp_set_value_number(mp_xy_part(v), pxy);
    mp_set_value_number(mp_yx_part(v), pyx);
    mp_set_value_number(mp_yy_part(v), pyy);
    mp_free_number(px);
    mp_free_number(py);
    mp_free_number(pxx);
    mp_free_number(pxy);
    mp_free_number(pyx);
    mp_free_number(pyy);
    p->name_type = mp_capsule_operation;
    cur_exp_type = mp_transform_type;
    mp_set_cur_exp_node(mp, p);
    mp_back_expr(mp);
}

void mp_push_path_value(MP mp, mp_knot k)
{
    cur_exp_type = mp_path_type;
    mp_set_cur_exp_knot(mp, k);
    mp_back_expr(mp);
}

void mp_push_tokens_value(MP mp, const char *str, size_t length)
{
    (void) mp;
    if (str && length > 0) {
        printf("push tokens is not yet implemented\n");
     // mp_check_script_result(mp, (char *) str);
    }
}

/*tex

This is it: the part of \MP\ that executes all those procedures we have written. Well---almost. We
haven't put the parsing subroutines into the program yet; and we'd better leave space for a few more
routines that may have been forgotten.

*/

static void check_for_mediation(MP mp);

static void mp_primary_error(MP mp)
{
    mp_value new_expr;
    memset(&new_expr, 0, sizeof(mp_value));
    mp_new_number(new_expr.data.n);
    mp_display_error(mp, NULL);
    mp_back_error(
        mp,
        "Nonnumeric part has been replaced by 0",
        "I've started to scan a pair (x,y), color (r,g,b), cmykcolor (c,m,y,k) or\n"
        "transform (tx,ty,xx,xy,yx,yy) but ran into a non-numeric type. I'll recover\n"
        "as good as possible."
    );
    mp_get_x_next(mp);
    mp_flush_cur_exp(mp, new_expr);
}

/*tex
    Scan a delimited primary.
*/

static void mp_do_command_left_delimiter(MP mp)
{
    mp_symbol l_delim = cur_sym;
    mp_symbol r_delim = eq_symbol(cur_sym);
    mp_get_x_next(mp);
    mp_scan_expression(mp);
    if ((cur_cmd == mp_comma_command) && (cur_exp_type >= mp_known_type)) {
        /*tex
            Scan the rest of a delimited set of numerics.
        */
        mp_node q = mp_new_value_node(mp);
        mp_node p1 = mp_stash_cur_exp(mp);
        mp_node r; /* temporary node */
        q->name_type = mp_capsule_operation;
        mp_get_x_next(mp);
        mp_scan_expression(mp);
        /*tex
            Make sure the second part of a pair or color has a numeric type.
        */
        if (cur_exp_type < mp_known_type) {
            mp_primary_error(mp);
        }
        if (cur_cmd != mp_comma_command) {
            /*tex
                Package the pair.
            */
            mp_init_pair_node(mp, q);
            r = mp_get_value_node(q);
            mp_stash_in(mp, mp_y_part(r));
            mp_unstash_cur_exp(mp, p1);
            mp_stash_in(mp, mp_x_part(r));
        } else {
            mp_node p2 = mp_stash_cur_exp(mp);
            /*tex
                Scan the last of a triplet of numerics.
            */
            mp_get_x_next(mp);
            mp_scan_expression(mp);
            if (cur_exp_type < mp_known_type) {
                mp_primary_error(mp);
            }
            if (cur_cmd != mp_comma_command) {
                /*tex
                    Package the rgb color.
                */
                mp_init_color_node(mp, q, mp_color_type);
                r = mp_get_value_node(q);
                mp_stash_in(mp, mp_blue_part(r));
                mp_unstash_cur_exp(mp, p1);
                mp_stash_in(mp, mp_red_part(r));
                mp_unstash_cur_exp(mp, p2);
                mp_stash_in(mp, mp_green_part(r));
            } else {
                mp_node p3 = mp_stash_cur_exp(mp);
                mp_get_x_next(mp);
                mp_scan_expression(mp);
                if (cur_exp_type < mp_known_type) {
                    mp_primary_error(mp);
                }
                if (cur_cmd != mp_comma_command) {
                    /*tex
                        Package the cmyk color.
                    */
                    mp_init_color_node(mp, q, mp_cmykcolor_type);
                    r = mp_get_value_node(q);
                    mp_stash_in(mp, mp_black_part(r));
                    mp_unstash_cur_exp(mp, p1);
                    mp_stash_in(mp, mp_cyan_part(r));
                    mp_unstash_cur_exp(mp, p2);
                    mp_stash_in(mp, mp_magenta_part(r));
                    mp_unstash_cur_exp(mp, p3);
                    mp_stash_in(mp, mp_yellow_part(r));
                } else {
                    mp_node p4 = mp_stash_cur_exp(mp);
                    mp_node p5;
                    mp_get_x_next(mp);
                    mp_scan_expression(mp);
                    if (cur_exp_type < mp_known_type) {
                        mp_primary_error(mp);
                        p5 = mp_stash_cur_exp(mp);
                        goto HERE;
                    }
                    if (cur_cmd != mp_comma_command) {
                        mp_primary_error(mp);
                        p5 = mp_stash_cur_exp(mp);
                        goto HERE;
                    }
                    p5 = mp_stash_cur_exp(mp);
                    mp_get_x_next(mp);
                    mp_scan_expression(mp);
                    if (cur_exp_type < mp_known_type) {
                        mp_primary_error(mp);
                    }
                    HERE:
                    mp_init_transform_node(mp, q);
                    /*tex Package the transform: |xx xy yx yy tx ty|. */
                    r = mp_get_value_node(q);
                    mp_stash_in(mp, mp_ty_part(r));
                    mp_unstash_cur_exp(mp, p5);
                    mp_stash_in(mp, mp_tx_part(r));
                    mp_unstash_cur_exp(mp, p4);
                    mp_stash_in(mp, mp_yy_part(r));
                    mp_unstash_cur_exp(mp, p3);
                    mp_stash_in(mp, mp_yx_part(r));
                    mp_unstash_cur_exp(mp, p2);
                    mp_stash_in(mp, mp_xy_part(r));
                    mp_unstash_cur_exp(mp, p1);
                    mp_stash_in(mp, mp_xx_part(r));
                }
            }
        }
        mp_check_delimiter(mp, l_delim, r_delim);
        cur_exp_type = q->type;
        mp_set_cur_exp_node(mp, q);
    } else {
        mp_check_delimiter(mp, l_delim, r_delim);
    }
}

/*tex
    Convert a suffix to a boolean.
*/

static void mp_do_command_void(MP mp)
{
    mp_value new_expr;
    memset(&new_expr, 0, sizeof(mp_value));
    mp_new_number(new_expr.data.n);
    mp_get_x_next(mp);
    mp_scan_suffix(mp);
    if (cur_exp_node == NULL) {
        mp_set_number_from_boolean(new_expr.data.n, mp_true_operation);
    } else {
        mp_set_number_from_boolean(new_expr.data.n, mp_false_operation);
    }
    mp_flush_cur_exp(mp, new_expr);
    cur_exp_node = NULL; /* !! do not replace with |mp_set_cur_exp_node(mp, )| !! */
    cur_exp_type = mp_boolean_type;
}

/*tex
    Scan a string constant.
*/

static void mp_do_command_string(MP mp)
{
    cur_exp_type = mp_string_type;
    mp_set_cur_exp_str(mp, cur_mod_str);
}

/*tex
    Scan a grouped primary. The local variable |group_line| keeps track of the line
    where a |begingroup| command occurred; this will be useful in an error message
    if the group doesn't actually end.
*/

static void mp_do_command_group(MP mp)
{
    int group_line = mp_true_line(mp); /* where a group began */
    if (mp_number_positive(internal_value(mp_tracing_commands_internal))) {
        mp_show_cmd_mod(mp, cur_cmd, cur_mod);
    }
    mp_save_boundary(mp);
    do {
        mp_do_statement(mp); /* ends with |cur_cmd >= semicolon| */
    } while (cur_cmd == mp_semicolon_command);
    if (cur_cmd != mp_end_group_command) {
        mp_formatted_back_error(mp, "I saw a 'begingroup' back there that hasn't been matched by 'endgroup'. So I've\n"
            "inserted 'endgroup' now.", "A group begun on line %d never ended", (int) group_line);
;
        set_cur_cmd(mp_end_group_command);
    }
    mp_unsave(mp);
    /*tex
        This might change |cur_type|, if independent variables are recycled.
    */
    if (mp_number_positive(internal_value(mp_tracing_commands_internal))) {
        mp_show_cmd_mod(mp, cur_cmd, cur_mod);
    }
}

/*tex
    Scan an internal numeric quantity. If an internal quantity appears all by itself on
    the left of an assignment, we return a token list of length one, containing the
    address of the internal quantity, with |name_type| equal to |mp_internal_operation|.
    (This accords with the conventions of the save stack, as described earlier.)
*/

static int mp_do_command_internal(MP mp, int my_var_flag)
{
    int qq = cur_mod;
    if (my_var_flag == mp_assignment_command) {
        mp_get_x_next(mp);
        if (cur_cmd == mp_assignment_command) {
            mp_set_cur_exp_node(mp, mp_new_symbolic_node(mp));
            mp_set_sym_info(cur_exp_node, qq);
            cur_exp_node->name_type = mp_internal_operation;
            cur_exp_type = mp_token_list_type;
            return 1;
        }
        mp_back_input(mp);
    }
    if (internal_type(qq) == mp_string_type) {
        mp_set_cur_exp_str(mp, internal_string(qq));
    } else {
        mp_set_cur_exp_value_number(mp, &(internal_value(qq)));
        // if (qq == mp_tracing_online_internal) {
        //     mp->run_internal(mp, 3, qq, mp_number_to_int(internal_value(qq)), internal_name(qq));
        // }
    }
    cur_exp_type = internal_type(qq);
    return 0;
}

/*tex
    Scan a primary that starts with a numeric token. A numeric token might be a
    primary by itself, or it might be the numerator of a fraction composed solely of
    numeric tokens, or it might multiply the primary that follows (provided that the
    primary doesn't begin with a plus sign or a minus sign). The code here uses the
    facts that |max_primary_command = plus_or_minus| and |max_primary_command-1 =
    numeric_token|. If a fraction is found that is less than unity, we try to retain
    higher precision when we use it in scalar multiplication.
*/

static int mp_do_command_numeric(MP mp, int my_var_flag)
{
    mp_number num, denom; /*tex For primaries that are fractions, like $1/2$. */
    (void) my_var_flag;
    mp_set_cur_exp_value_number(mp, &cur_mod_number);
    cur_exp_type = mp_known_type;
    mp_get_x_next(mp);
    if (cur_cmd != mp_slash_command) {
        mp_new_number(num);
        mp_new_number(denom);
    } else {
        mp_get_x_next(mp);
        if (cur_cmd != mp_numeric_command) {
            mp_back_input(mp);
            set_cur_cmd(mp_slash_command);
            set_cur_mod(mp_over_operation);
            set_cur_sym(mp->frozen_slash);
            return 1;
        } else {
            mp_new_number_clone(num, cur_exp_value_number);
            mp_new_number_clone(denom, cur_mod_number);
            if (mp_number_zero(denom)) {
                mp_error(mp, "Division by zero", "I'll pretend that you meant to divide by 1.");
            } else {
                mp_number ret;
                mp_new_number(ret);
                mp_make_scaled(ret, num, denom);
                mp_set_cur_exp_value_number(mp, &ret);
                mp_free_number(ret);
            }
            mp_check_arithmic(mp);
            mp_get_x_next(mp);
        }
    }
    if (cur_cmd >= mp_min_primary_command && cur_cmd < mp_numeric_command) {
        /* in particular, |cur_cmd<>plus_or_minus| */
        mp_number absnum, absdenom;
        mp_node p = mp_stash_cur_exp(mp);
        mp_scan_primary(mp);
        mp_new_number_abs(absnum, num);
        mp_new_number_abs(absdenom, denom);
        if (mp_number_greaterequal(absnum, absdenom) || (cur_exp_type < mp_color_type)) {
            mp_do_binary(mp, p, mp_times_operation);
        } else {
            mp_frac_mult(mp, &num, &denom);
            mp_free_value_node(mp, p);
        }
        mp_free_number(absnum);
        mp_free_number(absdenom);
    }
    mp_free_number(num);
    mp_free_number(denom);
    return 1;
}

/*tex
    Convert a suffix to a string.
*/

static void mp_do_command_str(MP mp)
{
    int selector = mp->selector;
    mp_get_x_next(mp);
    mp_scan_suffix(mp);
    mp->selector = mp_new_string_selector;
    /* Here the periods creep in, we could have a simple one. */
    mp_show_token_list(mp, cur_exp_node, NULL);
    /* */
    mp_flush_token_list(mp, cur_exp_node);
    mp_set_cur_exp_str(mp, mp_make_string(mp));
    mp->selector = selector;
    cur_exp_type = mp_string_type;
}

/*
    Scan a unary operation.
*/

static void mp_do_command_plus_or_minus(MP mp)
{
    int c = (int) cur_mod; /* a primitive operation code */
    mp_get_x_next(mp);
    mp_scan_primary(mp);
    mp_do_unary(mp, c);
}

/*tex
    Scan a binary operation with |of| between its operands.
*/

static void mp_do_command_of_binary(MP mp)
{
    mp_node p;             /*tex for list manipulation */
    int c = (int) cur_mod; /*tex a primitive operation code */
    mp_get_x_next(mp);
    mp_scan_expression(mp);
    if (cur_cmd != mp_of_command) {
        mp_string sname;
        int selector = mp->selector;
        mp->selector = mp_new_string_selector;
        mp_print_cmd_mod(mp, mp_of_binary_command, c);
        mp->selector = selector;
        sname = mp_make_string(mp);
        mp_formatted_back_error(mp, "I've got the first argument; will look now for the other.", "Missing 'of' has been inserted for %s", mp_str(mp, sname));
;
    }
    p = mp_stash_cur_exp(mp);
    mp_get_x_next(mp);
    mp_scan_primary(mp);
    mp_do_binary(mp, p, c);
}

/*tex
    Scan a variable primary; |goto restart| if it turns out to be a macro.
*/

static int mp_do_command_tag(MP mp, int my_var_flag)
{
    mp_node macro_ref = 0;    /*tex reference count for a suffixed macro */
    int tt = mp_vacuous_type; /*tex approximation to the type of the variable-so-far */
    mp_node pre_head = mp_new_symbolic_node(mp);
    mp_node tail = pre_head;
    mp_node post_head = NULL;
    while (1) {
        mp_node t = mp_cur_tok(mp);
        tail->link = t;
        if (tt != mp_undefined_type) {
            /*tex
                Find the approximate type |tt| and corresponding~|q|. Every time we call
                |get_x_next|, there's a chance that the variable we've been looking at
                will disappear. Thus, we cannot safely keep |q| pointing into the
                variable structure; we need to start searching from the root each time.
            */
            mp_node p = pre_head->link;
            mp_node q = NULL;
            mp_symbol qq = mp_get_sym_sym(p);
            tt = mp_undefined_type;
            // if (eq_type(qq) % mp_outer_tag_command == mp_tag_command) {
            if (eq_type(qq) == mp_tag_command) {
                q = eq_node(qq);
                if (q == NULL) {
                    goto DONE; /* done */
                }
                while (1) {
                    p = p->link;
                    if (p == NULL) {
                        tt = q->type;
                        goto DONE; /* done */
                    }
                    if (q->type != mp_structured_type) {
                        goto DONE; /* done */
                    }
                    /*tex The |mp_collective_subscript| attribute: */
                    q = mp_get_attribute_head(q)->link;
                    if (p->type == mp_symbol_node_type) {
                        /*tex it's not a subscript */
                        do {
                            q = q->link;
                        } while (! (mp_get_hashloc(q) >= mp_get_sym_sym(p)));
                        if (mp_get_hashloc(q) > mp_get_sym_sym(p)) {
                            goto DONE; /* done */
                        }
                    }
                }
            }
          DONE:
            if (tt >= mp_unsuffixed_macro_type) {
                /*tex
                    Either begin an unsuffixed macro call or prepare for a suffixed one.
                */
                tail->link = NULL;
                if (tt > mp_unsuffixed_macro_type) {
                    /* |tt=mp_suffixed_macro| */
                    post_head = mp_new_symbolic_node(mp);
                    tail = post_head;
                    tail->link = t;
                    tt = mp_undefined_type;
                    macro_ref = mp_get_value_node(q);
                    mp_add_mac_ref(macro_ref);
                } else {
                    /*tex
                        Set up unsuffixed macro call and |goto restart|. The only
                        complication associated with macro calling is that the prefix
                        and \quote {at} parameters must be packaged in an appropriate
                        list of lists.
                    */
                    mp_node p = mp_new_symbolic_node(mp);
                    mp_set_sym_sym(pre_head, pre_head->link);
                    pre_head->link = p;
                    mp_set_sym_sym(p, t);
                    mp_macro_call(mp, mp_get_value_node(q), pre_head, NULL);
                    mp_get_x_next(mp);
                    return 2; /* restart */
                }
            }
        }
        mp_get_x_next(mp);
        tail = t;
        if (cur_cmd == mp_left_bracket_command) {
            /*tex
                Scan for a subscript; replace |cur_cmd| by |numeric_token| if found.
            */
            mp_get_x_next(mp);
            mp_scan_expression(mp);
            if (cur_cmd != mp_right_bracket_command) {
                /*tex
                    Put the left bracket and the expression back to be rescanned. The
                    left bracket that we thought was introducing a subscript might have
                    actually been the left bracket in a mediation construction like
                    |x[a,b]|. So we don't issue an error message at this point; but we
                    do want to back up so as to avoid any embarrassment about our
                    incorrect assumption.
                */
                mp_back_input(mp);
                /*tex That was the token following the current expression. */
                mp_back_expr(mp);
                set_cur_cmd(mp_left_bracket_command);
                set_cur_mod_number(mp_zero_t);
                set_cur_sym(mp->frozen_left_bracket);
            } else {
                if (cur_exp_type != mp_known_type) {
                    mp_bad_subscript(mp);
                }
                set_cur_cmd(mp_numeric_command);
                set_cur_mod_number(cur_exp_value_number);
                set_cur_sym(NULL);
            }
        }
        if (cur_cmd > mp_max_suffix_token) {
            break;
        } else if (cur_cmd < mp_min_suffix_token) {
            break;
        }
    }
    /*tex
        Now |cur_cmd| is |internal_quantity|, |tag_token|, or |numeric_token|. Handle
        unusual cases that masquerade as variables, and |goto restart| or |goto done| if
        appropriate; otherwise make a copy of the variable and |goto done| If the
        variable does exist, we also need to check for a few other special cases before
        deciding that a plain old ordinary variable has, indeed, been scanned.
    */
    if (post_head != NULL) {
        /*tex
            Set up suffixed macro call and |goto restart|. If the \quote {variable} that
            turned out to be a suffixed macro no longer exists, we don't care, because
            we have reserved a pointer (|macro_ref|) to its token list.
        */
        mp_node p, q;
        mp_back_input(mp);
        p = mp_new_symbolic_node(mp);
        q = post_head->link;
        mp_set_sym_sym(pre_head, pre_head->link);
        pre_head->link = post_head;
        mp_set_sym_sym(post_head, q);
        post_head->link = p;
        mp_set_sym_sym(p, q->link);
        q->link = NULL;
        mp_macro_call(mp, macro_ref, pre_head, NULL);
        mp_decr_mac_ref(macro_ref);
        mp_get_x_next(mp);
        return 2; /* restart */
    } else {
        mp_node q = pre_head->link;
        mp_free_symbolic_node(mp, pre_head);
        if (cur_cmd == my_var_flag) {
            cur_exp_type = mp_token_list_type;
            mp_set_cur_exp_node(mp, q);
            return 1; /* done */
        } else {
            mp_node p = mp_find_variable(mp, q);
            if (p != NULL) {
                mp_make_exp_copy(mp, p, 27);
            } else {
                char *msg = mp_obliterated(mp, q);
                mp_value new_expr;
                memset(&new_expr, 0, sizeof(mp_value));
                mp_new_number(new_expr.data.n);
                mp_back_error(
                    mp,
                    msg,
                    "While I was evaluating the suffix of this variable, something was redefined, and\n"
                    "it's no longer a variable! In order to get back on my feet, I've inserted '0'\n"
                    "instead."
                );
                mp_memory_free(msg);
                mp_get_x_next(mp);
                mp_flush_cur_exp(mp, new_expr);
            }
            mp_flush_node_list(mp, q);
            return 1; /* done */
        }
    }
    return 0;
}

void mp_scan_primary(MP mp)
{
    mp_command_code my_var_flag = mp->var_flag;
    mp->var_flag = 0;
  RESTART:
    mp_check_arithmic(mp);
    switch (cur_cmd) {
        case mp_left_delimiter_command:
            mp_do_command_left_delimiter(mp);
            break;
        case mp_begin_group_command:
            mp_do_command_group(mp);
            break;
        case mp_string_command:
            mp_do_command_string(mp);
            break;
        case mp_numeric_command:
            if (mp_do_command_numeric(mp, my_var_flag)) {
                goto DONE;
            } else {
                break;
            }
        case mp_nullary_command:
            mp_do_command_nullary(mp, cur_mod);
            break;
        case mp_unary_command:
        case mp_type_name_command:
        case mp_cycle_command:
        case mp_plus_or_minus_command:
            mp_do_command_plus_or_minus(mp);
            goto DONE;
        case mp_of_binary_command:
            mp_do_command_of_binary(mp);
            goto DONE;
        case mp_str_command:
            mp_do_command_str(mp);
            goto DONE;
        case mp_void_command:
            mp_do_command_void(mp);
            goto DONE;
        case mp_internal_command:
            if (mp_do_command_internal(mp, my_var_flag)) {
                goto DONE;
            } else {
                break;
            }
        case mp_capsule_command:
            mp_make_exp_copy(mp, cur_mod_node, 26);
            break;
        case mp_tag_command:
            switch (mp_do_command_tag(mp, my_var_flag)) {
                case 1:
                    goto DONE;
                case 2:
                    goto RESTART;
                default:
                    break;
            }
        default:
            mp_bad_exp(mp, "A primary");
            goto RESTART;
    }
    /*tex The routines jump over this if they don't want this. */
    mp_get_x_next(mp);
  DONE:
    check_for_mediation(mp);
}

static void check_for_mediation(MP mp)
{
    if (cur_cmd == mp_left_bracket_command && cur_exp_type >= mp_known_type) {
        /* Scan a mediation construction */
        mp_node p = mp_stash_cur_exp(mp);
        mp_get_x_next(mp);
        mp_scan_expression(mp);
        if (cur_cmd != mp_comma_command) {
            /*tex
                Put the left bracket and the expression back to be rescanned. The left bracket that
                we thought was introducing a subscript might have actually been the left bracket in
                a mediation construction like |x[a,b]|. So we don't issue an error message at this
                point; but we do want to back up so as to avoid any embarrassment about our
                incorrect assumption.
            */
            mp_back_input(mp);
            /* that was the token following the current expression */
            mp_back_expr(mp);
            set_cur_cmd(mp_left_bracket_command);
            set_cur_mod_number(mp_zero_t);
            set_cur_sym(mp->frozen_left_bracket);
            mp_unstash_cur_exp(mp, p);
        } else {
            mp_node q = mp_stash_cur_exp(mp);
            mp_node r;
            mp_get_x_next(mp);
            mp_scan_expression(mp);
            if (cur_cmd != mp_right_bracket_command) {
                mp_back_error(
                    mp,
                    "Missing ']' has been inserted",
                    "I've scanned an expression of the form 'a[b,c', so a right bracket should have\n"
                    "come next. I shall pretend that one was there."
                );
            }
            r = mp_stash_cur_exp(mp);
            mp_make_exp_copy(mp, q, 28);
            mp_do_binary(mp, r, mp_minus_operation);
            mp_do_binary(mp, p, mp_times_operation);
            mp_do_binary(mp, q, mp_plus_operation);
            mp_get_x_next(mp);
        }
    }
}

void mp_scan_suffix(MP mp)
{
    mp_node h = mp_new_symbolic_node(mp); /*tex head of the list being built */
    mp_node t = h;                        /*tex tail of the list being built */
    while (1) {
        mp_node p;
        if (cur_cmd == mp_left_bracket_command) {
            /*tex
                Scan a bracketed subscript and set |cur_cmd:=numeric_token|.
            */
            mp_get_x_next(mp);
            mp_scan_expression(mp);
            if (cur_exp_type != mp_known_type) {
                mp_bad_subscript(mp);
            }
            if (cur_cmd != mp_right_bracket_command) {
                mp_back_error(
                    mp,
                    "Missing ']' has been inserted",
                    "I've seen a '[' and a subscript value, in a suffix, so a right bracket should\n"
                    "have come next. I shall pretend that one was there."
                );
            }
            set_cur_cmd(mp_numeric_command);
            set_cur_mod_number(cur_exp_value_number);
        }
        if (cur_cmd == mp_numeric_command) {
            mp_number arg1;
            mp_new_number_clone(arg1, cur_mod_number);
            p = mp_new_num_tok(mp, &arg1);
            mp_free_number(arg1);
        } else if ((cur_cmd == mp_tag_command) || (cur_cmd == mp_internal_command)) {
            p = mp_new_symbolic_node(mp);
            mp_set_sym_sym(p, cur_sym);
            p->name_type = cur_sym_mod;
        } else {
            break;
        }
        t->link = p;
        t = p;
        mp_get_x_next(mp);
    }
    mp_set_cur_exp_node(mp, h->link);
    mp_free_symbolic_node(mp, h);
    cur_exp_type = mp_token_list_type;
}

void mp_scan_secondary(MP mp)
{
    mp_node cc = NULL;
    mp_symbol mac_name = NULL; /* token defined with |primarydef| */
  RESTART:
    if ((cur_cmd < mp_min_primary_command) || (cur_cmd > mp_max_primary_command)) {
        mp_bad_exp(mp, "A secondary");
    }
    mp_scan_primary(mp);
  CONTINUE:
    if (cur_cmd <= mp_max_secondary_command && cur_cmd >= mp_min_secondary_command) {
        mp_node p = mp_stash_cur_exp(mp);
        int d = cur_cmd;
        int c = cur_mod;
        if (d == mp_primary_def_command) {
            cc = cur_mod_node;
            mac_name = cur_sym;
            mp_add_mac_ref(cc);
        }
        mp_get_x_next(mp);
        mp_scan_primary(mp);
        if (d == mp_primary_def_command) {
            mp_back_input(mp);
            mp_binary_mac(mp, p, cc, mac_name);
            mp_decr_mac_ref(cc);
            mp_get_x_next(mp);
            goto RESTART;
        } else {
            mp_do_binary(mp, p, c);
            goto CONTINUE;
        }
    }
}

void mp_scan_tertiary(MP mp)
{
    mp_node cc = NULL;
    mp_symbol mac_name = NULL; /* token defined with |secondarydef| */
  RESTART:
    if ((cur_cmd < mp_min_primary_command) || (cur_cmd > mp_max_primary_command)) {
        mp_bad_exp(mp, "A tertiary");
    }
    mp_scan_secondary(mp);
  CONTINUE:
    if (cur_cmd <= mp_max_tertiary_command && cur_cmd >= mp_min_tertiary_command) {
        mp_node p = mp_stash_cur_exp(mp);
        int d = cur_cmd;
        int c = cur_mod;
        if (d == mp_secondary_def_command) {
            cc = cur_mod_node;
            mac_name = cur_sym;
            mp_add_mac_ref(cc);
        }
        mp_get_x_next(mp);
        mp_scan_secondary(mp);
        if (d == mp_secondary_def_command) {
            mp_back_input(mp);
            mp_binary_mac(mp, p, cc, mac_name);
            mp_decr_mac_ref(cc);
            mp_get_x_next(mp);
            goto RESTART;
        } else {
            mp_do_binary(mp, p, c);
            goto CONTINUE;
        }
    }
}

void mp_scan_expression(MP mp)
{
    int my_var_flag = mp->var_flag;
    mp_check_expansion_depth(mp);
  RESTART:
    if ((cur_cmd < mp_min_primary_command) || (cur_cmd > mp_max_primary_command)) {
        mp_bad_exp(mp, "An");
    }
    mp_scan_tertiary(mp);
  CONTINUE:
    if (cur_cmd <= mp_max_expression_command && cur_cmd >= mp_min_expression_command) {
        if ((cur_cmd != mp_equals_command) || (my_var_flag != mp_assignment_command)) {
            mp_node cc = NULL;
            mp_symbol mac_name = NULL; /*tex Token defined with |tertiarydef|. */
            mp_node p = mp_stash_cur_exp(mp);
            int d = cur_cmd;
            int c = cur_mod;
            if (d == mp_tertiary_def_command) {
                cc = cur_mod_node;
                mac_name = cur_sym;
                mp_add_mac_ref(cc);
            }
            if ((d < mp_ampersand_command) || ((d == mp_ampersand_command) && ((p->type == mp_pair_type) || (p->type == mp_path_type)))) {
                /*tex
                    Scan a path construction operation, but |return| if |p| has the wrong type.
                */
                mp_unstash_cur_exp(mp, p);
                if (! mp_scan_path(mp)) {
                    mp->expand_depth_count--;
                    return;
                }
            } else {
                mp_get_x_next(mp);
                mp_scan_tertiary(mp);
                if (d != mp_tertiary_def_command) {
                    mp_do_binary(mp, p, c);
                } else {
                    mp_back_input(mp);
                    mp_binary_mac(mp, p, cc, mac_name);
                    mp_decr_mac_ref(cc);
                    mp_get_x_next(mp);
                    goto RESTART;
                }
            }
            goto CONTINUE;
        }
    }
    mp->expand_depth_count--;
}

static void force_valid_tension_setting(MP mp)
{
    if ((cur_exp_type != mp_known_type) || mp_number_less(cur_exp_value_number, mp_min_tension)) {
        mp_value new_expr;
        memset(&new_expr, 0, sizeof(mp_value));
        mp_new_number(new_expr.data.n);
        mp_number_clone(new_expr.data.n, mp_unity_t);
        mp_display_error(mp, NULL);
        mp_back_error(
            mp,
            "Improper tension has been set to 1",
            "The expression above should have been a number >= 3/4."
        );
        mp_get_x_next(mp);
        mp_flush_cur_exp(mp, new_expr);
    }
}

/*tex

The path constructor is somewhat complicated. We start with a pair or path and in the later case we
have to go to the end. Then we check for curly braced curl or direction settings (separated by |..|
when we have two), tension specifiers, or controls. When we finally pick up a point (after the
mandate |..|) we check for a cycle command and we abuse that command code to also provide a point
relative to the previous, with absolute x or y, or a combination which depends on the following
numeric or pair.

Finally we wrap up, and \METAPOST\ calculates the relation between the previous and current point
and then moves on to the next point specification. Because all this magick is packed into one
constructor there are some |goto|'s involved and also some |command| and |operation| tracking and
because an expression looks ahead (after all it has to know when it ends) we know what is coming
after it. The next function not only looks complicated, but also is.

*/

static int mp_scan_path(MP mp)
{
    mp_knot path_p;    /*tex first */
    mp_knot path_q;    /*tex last  */
    mp_knot pp = NULL; /*tex left  */
    mp_knot qq = NULL; /*tex right */
    mp_number x, y;    /*tex explicit coordinates or tension at a path join */
    int command;       /*tex command code, might change as we go */
    int operation;     /*tex operation (subcommand) code, might change as we go */
    int cycle = 0;     /*tex did a path expression just end with |cycle|? */
    int future = 0;
    int knottype = mp_endpoint_knot; /*tex knot type following a path join */
    /*tex
        Convert the left operand, |p|, into a partial path ending at~|q|; but |return| if |p|
        doesn't have a suitable type. Keep in mind that as we progress, cur_cmd can be ahead
        of the expression we just consumed.
    */
    mp_number_clone(mp->previous_x, mp_inf_t);
    mp_number_clone(mp->previous_y, mp_inf_t);
    switch (cur_exp_type) {
        case mp_pair_type:
            {
                path_p = mp_pair_to_knot(mp);
                path_q = path_p;
                break;
            }
        case mp_path_type:
            {
                path_p = cur_exp_knot;
                path_q = mp_prev_knot(path_p);
                /*tex
                    Open up a cycle. The copy of the first knot ends the subpath, and when |&&|
                    follows it stays the end, so we mark it: the backend can then close the
                    subpath (a join instead of two caps). Any other join clears the mark.
                */
                if (mp_left_type(path_p) != mp_endpoint_knot) {
                    mp_knot r = mp_copy_knot(mp, path_p);
                    mp_prev_knot(r) = path_q;
                    mp_next_knot(path_q) = r;
                    r->closed = mp_knotstate(path_p) == mp_regular_knot;
                    path_q = r;
                }
                break;
            }
        default:
            return 0;
    }
    mp_left_type(path_p) = mp_open_knot;
    mp_right_type(path_q) = mp_open_knot;
    mp_new_number(y);
    mp_new_number(x);
  CONTINUE_PATH:
    /*tex
        Determine the path join parameters; but |goto finish_path| if there's only a direction
        specifier At this point |cur_cmd| is either |ampersand|, |left_brace|, or |path_join|.
    */
    future = 0;
    switch (cur_cmd) {
        case mp_path_connect_command:
            {
                /*tex
                    This is a shortcut for the macro |--| that is defined as |{curl 1} .. {curl 1}|
                    so that we avoid scanning and (temporary) allocations, which could somewhat
                    (not that much in practice) pay off when we construct enormous paths.
                */
                command = cur_cmd;
                operation = cur_mod;
                /* { curl 1 } */
                knottype = mp_curl_knot;
                mp_right_type(path_q) = mp_curl_knot;
                mp_set_number_to_unity(path_q->right_given);
                if (mp_left_type(path_q) == mp_open_knot) {
                    mp_left_type(path_q) = mp_curl_knot;
                    mp_set_number_to_unity(path_q->left_given);
                }
                /* .. */
                mp_set_number_to_unity(path_q->right_tension);
                mp_set_number_to_unity(y);
                /* { curl 1 } */
                mp_set_number_to_unity(x);
                mp_get_x_next(mp);
                goto DONE_2;
            }
        case mp_left_brace_command:
            {
                /*tex
                    Put the pre-join direction information into node |q|. At this point
                    |mp_right_type(q)| is usually |open|, but it may have been set to some
                    other value by a previous operation. We must maintain the value of
                    |mp_right_type(q)| in cases such as |.. { curl 2} ..| or |.. {z(0,0)}
                    ..|.
                */
                knottype = mp_scan_direction(mp);
                if (knottype != mp_open_knot) {
                    mp_right_type(path_q) = (unsigned char) knottype;
                    mp_number_clone(path_q->right_given, cur_exp_value_number);
                    if (mp_left_type(path_q) == mp_open_knot) {
                        mp_left_type(path_q) = (unsigned char) knottype;
                        mp_number_clone(path_q->left_given, cur_exp_value_number);
                        /*tex Note that |left_given(q) = left_curl(q)|. */
                    }
                }
                break;
                /*tex We now can have a join command. */
            }
     // case mp_path_join_command:
     //     /* according to the comment above */
     //     break;
     // case mp_ampersand_command:
     //     /* according to the comment above */
     //     break;
        default:
            break;
    }
    command = cur_cmd;
    operation = cur_mod;
    if (command == mp_path_join_command) {
        /*tex Determine the tension and/or control points. */
        mp_get_x_next(mp);
        switch (cur_cmd) {
            case mp_tension_command:
                /*tex
                    Set explicit tensions. Checking if the number is |mp_at_least_command| code is
                    kind of curious. We could just have a boolean instead.
                */
// int atleast = 0;
                mp_get_x_next(mp);
                mp_set_number_from_scaled(y, cur_cmd);
// atleast = cur_cmd == mp_at_least_command;
// if (atleast) {
                if (cur_cmd == mp_at_least_command) {
                    mp_get_x_next(mp);
                }
                mp_scan_primary(mp);
                force_valid_tension_setting(mp);
// if (atleast && is_number(cur_exp_value_number)) {
                if (mp_number_to_scaled(y) == mp_at_least_command && is_number(cur_exp_value_number)) {
                    mp_number_negate(cur_exp_value_number);
                }
                mp_number_clone(path_q->right_tension, cur_exp_value_number);
                /* */
                if (cur_cmd == mp_and_command) {
                    mp_get_x_next(mp);
                    mp_set_number_from_scaled(y, cur_cmd);
                    if (cur_cmd == mp_at_least_command) {
                        mp_get_x_next(mp);
                    }
                    mp_scan_primary(mp);
                    force_valid_tension_setting(mp);
                    if (mp_number_to_scaled(y) == mp_at_least_command && is_number(cur_exp_value_number)) {
                        mp_number_negate(cur_exp_value_number);
                    }
                }
                mp_number_clone(y, cur_exp_value_number);
                break;
            case mp_controls_command:
                /*tex Set explicit control points. */
                {
                    int mode = cur_mod;
                    mp_right_type(path_q) = mp_explicit_knot;
                    knottype = mp_explicit_knot;
                    mp_get_x_next(mp);
                    mp_scan_primary(mp);
                    mp_known_pair(mp);
                    switch (mode) {
                        case mp_both_controls_code:
                            {
                                mp_number_clone(path_q->right_x, mp->cur_x);
                                mp_number_clone(path_q->right_y, mp->cur_y);
                                if (cur_cmd == mp_and_command) {
                                    mp_get_x_next(mp);
                                    mp_scan_primary(mp);
                                    mp_known_pair(mp);
                                }
                                mp_number_clone(x, mp->cur_x);
                                mp_number_clone(y, mp->cur_y);
                                break;
                            }
                        case mp_first_control_code:
                            {
                                mp_number_clone(path_q->right_x, mp->cur_x);
                                mp_number_clone(path_q->right_y, mp->cur_y);
                                future = 1;
                                break;
                            }
                        case mp_second_control_code:
                            {
                                mp_number_clone(x, mp->cur_x);
                                mp_number_clone(y, mp->cur_y);
                                mp_number_clone(path_q->right_x, path_q->x_coord);
                                mp_number_clone(path_q->right_y, path_q->y_coord);
                                break;
                            }
                    }
                }
                break;
            default:
                /*tex Default tension. */
                mp_set_number_to_unity(path_q->right_tension);
                mp_set_number_to_unity(y);
                goto DONE_1;
        }
        if (cur_cmd != mp_path_join_command) {
            mp_back_error(
                mp,
                "Missing '..' has been inserted",
                "A path join command should end with two dots."
            );
        }
    } else if (command != mp_ampersand_command) {
        goto FINISH_PATH;
    }
    mp_get_x_next(mp);
  DONE_1:
    if (cur_cmd == mp_left_brace_command) {
        /*tex
            Put the post-join direction information into |x| and |t|. Since |left_tension| and
            |mp_left_y| share the same position in knot nodes, and since |left_given| is similarly
            equivalent to |left_x|, we use |x| and |y| to hold the given direction and tension
            information when there are no explicit control points.
        */
        knottype = mp_scan_direction(mp);
        if (mp_right_type(path_q) != mp_explicit_knot) {
            mp_number_clone(x, cur_exp_value_number);
        } else {
            /*tex
                The direction information is superfluous.
            */
            knottype = mp_explicit_knot;
        }
    } else if (mp_right_type(path_q) != mp_explicit_knot) {
        knottype = mp_open_knot;
        mp_set_number_to_zero(x);
    }
  DONE_2:
    if (cur_cmd == mp_cycle_command) {
        /*tex
            Get ready to close a cycle. If a user tries to define an entire path by saying |(x,y)
            \&cycle|, we silently change the specification to |(x,y)..cycle|, since a cycle
            shouldn't have length zero.
        */
        switch (cur_mod) {
            case mp_cycle_operation:
                {
                    cycle = 1;
                    mp_get_x_next(mp);
                    pp = path_p;
                    qq = path_p;
                    if (command == mp_ampersand_command && path_p == path_q) {
                        command = mp_path_join_command;
                        mp_set_number_to_unity(path_q->right_tension);
                        mp_set_number_to_unity(y);
                    }
                    mp_number_clone(mp->previous_x, mp_inf_t);
                    mp_number_clone(mp->previous_y, mp_inf_t);
                    break;
                }
            case mp_no_cycle_operation:
                {
                    mp_get_x_next(mp);
                    qq = pp;
                    mp_number_clone(mp->previous_x, mp_inf_t);
                    mp_number_clone(mp->previous_y, mp_inf_t);
                    goto FINISH_PATH;
                }
            case mp_recycle_operation:
                {
                    if (path_p != path_q) {
                        mp_knot pq = mp_prev_knot(path_q);
                     // printf(">>> %i %i\n",mp_right_type(pq),mp_right_type(path_q));
                        mp_free_knot(mp, path_q);
                        path_q = pq;
                        mp_next_knot(path_q) = NULL;
                        pq = mp_prev_knot(path_q);
                        mp_number_clone(mp->last_x, path_q->x_coord);
                        mp_number_clone(mp->last_y, path_q->y_coord);
                        if  (path_p == pq) {
                            mp_number_clone(mp->previous_x, mp_inf_t);
                            mp_number_clone(mp->previous_y, mp_inf_t);
                        } else {
                            mp_number_clone(mp->previous_x, pq->x_coord);
                            mp_number_clone(mp->previous_y, pq->y_coord);
                        }
                    }
                    mp_get_x_next(mp);
                    qq = path_q;
                    goto CONTINUE_PATH;
                }
            case mp_x_relative_operation:
                mp_scan_tertiary(mp);
                if (cur_exp_type == mp_known_type) {
                    pp = mp_numeric_to_knot_x(mp, path_q->x_coord, path_q->y_coord);
                } else {
                    mp_bad_unary(mp, mp_x_relative_operation);
                    pp = mp_numeric_to_knot_no(mp, path_q->x_coord, path_q->y_coord);
                }
                qq = pp;
                break;
            case mp_x_absolute_operation:
                mp_scan_tertiary(mp);
                if (cur_exp_type == mp_pair_type) {
                    pp = mp_pair_to_knot_xy(mp, mp_zero_t, path_q->y_coord);
                } else if (cur_exp_type == mp_known_type) {
                    pp = mp_numeric_to_knot_x(mp, mp_zero_t, path_q->y_coord);
                } else {
                    mp_bad_unary(mp, mp_x_absolute_operation);
                    pp = mp_numeric_to_knot_no(mp, mp_zero_t, path_q->y_coord);
                }
                qq = pp;
                break;
            case mp_y_relative_operation:
                mp_scan_tertiary(mp);
                if (cur_exp_type == mp_known_type) {
                    pp = mp_numeric_to_knot_y(mp, path_q->x_coord, path_q->y_coord);
                } else {
                    mp_bad_unary(mp, mp_y_relative_operation);
                    pp = mp_numeric_to_knot_no(mp, path_q->x_coord, path_q->y_coord);
                }
                qq = pp;
                break;
            case mp_y_absolute_operation:
                mp_scan_tertiary(mp);
                if (cur_exp_type == mp_pair_type) {
                    pp = mp_pair_to_knot_xy(mp, path_q->x_coord, mp_zero_t);
                } else if (cur_exp_type == mp_known_type) {
                    pp = mp_numeric_to_knot_y(mp, path_q->x_coord, mp_zero_t);
                } else {
                    mp_bad_unary(mp, mp_y_absolute_operation);
                    pp = mp_numeric_to_knot_no(mp, path_q->x_coord, mp_zero_t);
                }
                qq = pp;
                break;
            case mp_xy_relative_operation:
                mp_scan_tertiary(mp);
                if (cur_exp_type == mp_pair_type) {
                    pp = mp_pair_to_knot_xy(mp, path_q->x_coord, path_q->y_coord);
                } else if (cur_exp_type == mp_known_type) {
                    pp = mp_numeric_to_knot_xy(mp, path_q->x_coord, path_q->y_coord);
                } else {
                    mp_bad_unary(mp, mp_xy_relative_operation);
                    pp = mp_numeric_to_knot_no(mp, path_q->x_coord, path_q->y_coord);
                }
                qq = pp;
                break;
            case mp_xy_absolute_operation:
                mp_scan_tertiary(mp);
                if (cur_exp_type == mp_pair_type) {
                    pp = mp_pair_to_knot_xy(mp, mp_zero_t, mp_zero_t);
                } else if (cur_exp_type == mp_known_type) {
                    pp = mp_numeric_to_knot_xy(mp, mp_zero_t, mp_zero_t);
                } else {
                    mp_bad_unary(mp, mp_xy_absolute_operation);
                    pp = mp_numeric_to_knot_no(mp, mp_zero_t, mp_zero_t);
                }
                qq = pp;
                break;
        }
    } else {
// mp_number_clone(mp->previous_x, mp_inf_t);
// mp_number_clone(mp->previous_y, mp_inf_t);
        mp_scan_tertiary(mp);
        /*tex
            Convert the right operand, |cur_exp|, into a partial path from |pp| to~|qq|.
        */
        if (cur_exp_type != mp_path_type) {
            pp = mp_pair_to_knot(mp);
            qq = pp;
        } else {
            pp = cur_exp_knot;
            qq = mp_prev_knot(pp);
            if (mp_left_type(pp) != mp_endpoint_knot) {
                /*tex Open up a cycle, and mark the copy when the cycle starts a subpath. */
                mp_knot r = mp_copy_knot(mp, pp);
                mp_prev_knot(r) = qq;
                mp_next_knot(qq) = r;
                r->closed = command == mp_ampersand_command
                    && (operation == mp_just_append_operation || operation == mp_tolerant_append_operation)
                    && mp_knotstate(pp) == mp_regular_knot;
                qq = r;
            }
        }
        mp_left_type(pp) = mp_open_knot;
        mp_right_type(qq) = mp_open_knot;
    }
    if (future) {
        mp_number_clone(x, pp->x_coord);
        mp_number_clone(y, pp->y_coord);
    }
    /*tex
        Join the partial paths and reset |p| and |q| to the head and tail of the result. We use a
        switch here because it's more clear an the compiler will deal with the single case anyway
        and at some point we might combine and turn into functions.
    */
    if (command == mp_ampersand_command) {
        switch (operation) {
            case mp_concat_operation:
                if (! (mp_number_equal(path_q->x_coord, pp->x_coord)) || ! (mp_number_equal(path_q->y_coord, pp->y_coord))) {
                    if (mp_number_greater(internal_value(mp_join_tolerance_internal), mp_zero_t)) {
                        mp_number dx, dy;
                        mp_new_number_from_sub(dx, path_q->x_coord, pp->x_coord);
                        mp_new_number_from_sub(dy, path_q->y_coord, pp->y_coord);
                        mp_number_abs(dx);
                        mp_number_abs(dy);
                        if (mp_number_lessequal(dx, internal_value(mp_join_tolerance_internal))
                         && mp_number_lessequal(dy, internal_value(mp_join_tolerance_internal))) {
                            mp_number_half(dx);
                            mp_number_half(dy);
                            if (mp_number_less(path_q->x_coord, pp->x_coord)) {
                                mp_number_add(path_q->x_coord, dx);
                                mp_number_subtract(pp->x_coord, dx);
                            } else {
                                mp_number_subtract(path_q->x_coord, dx);
                                mp_number_add(pp->x_coord, dx);
                            }
                            if (mp_number_less(path_q->y_coord, pp->y_coord)) {
                                mp_number_add(path_q->y_coord, dy);
                                mp_number_subtract(pp->y_coord, dy);
                            } else {
                                mp_number_subtract(path_q->y_coord, dy);
                                mp_number_add(pp->y_coord, dy);
                            }
                            mp_free_number(dx);
                            mp_free_number(dy);
                            break;
                        } else {
                            mp_free_number(dx);
                            mp_free_number(dy);
                        }
                    }
                    /* todo: < 0 then skip error (warning) */
                    mp_back_error(
                        mp,
                        "Paths don't touch; '&' will be changed to '..'",
                        "When you join paths 'p & q', the ending point of p must be exactly equal to the\n"
                        "starting point of q. So I'm going to pretend that you said 'p .. q' instead."
                    );
                    /* todo: -- instead of .. */
                    mp_get_x_next(mp);
                    command = mp_path_join_command;
                    mp_set_number_to_unity(path_q->right_tension);
                    mp_set_number_to_unity(y);
                }
                break;
            case mp_just_append_operation:
            case mp_tolerant_concat_operation:
            case mp_tolerant_append_operation:
                break;
        }
    }
    /*tex
        Plug an opening in |mp_right_type(pp)|, if possible
    */
    if (mp_right_type(pp) == mp_open_knot && ((knottype == mp_curl_knot) || (knottype == mp_given_knot))) {
        mp_right_type(pp) = (unsigned char) knottype;
        mp_number_clone(pp->right_given, x);
    }
    if (command == mp_ampersand_command) {
        /*tex
            Splice independent paths together.
        */
        switch (operation) {
            case mp_concat_operation:      // &
            case mp_just_append_operation: // &&
                break;
            case mp_tolerant_concat_operation:
            case mp_tolerant_append_operation:
                {
                    mp_number dx, dy;
                    mp_new_number_from_sub(dx, path_q->x_coord, pp->x_coord);
                    mp_new_number_from_sub(dy, path_q->y_coord, pp->y_coord);
                    mp_number_abs(dx);
                    mp_number_abs(dy);
                    if (mp_number_lessequal(dx, mp_epsilon_t) && mp_number_lessequal(dy, mp_epsilon_t)) {
                        mp_set_number_half_from_addition(dx, path_q->x_coord, pp->x_coord);
                        mp_set_number_half_from_addition(dy, path_q->y_coord, pp->y_coord);
                        mp_number_clone(pp->left_x, dx);
                        mp_number_clone(path_q->right_x, dx);
                        mp_number_clone(pp->left_y, dy);
                        mp_number_clone(path_q->right_y, dy);
                    }
                    operation = operation == mp_tolerant_concat_operation ? mp_concat_operation : mp_just_append_operation;
                    mp_free_number(dx);
                    mp_free_number(dy);
                    break;
                }
        }
        /* Now we only have concat or append left: */
        switch (operation) {
            case mp_concat_operation:
                {
                    path_q->closed = 0;
                    if (mp_left_type(path_q) == mp_open_knot && mp_right_type(path_q) == mp_open_knot) {
                        mp_left_type(path_q) = mp_curl_knot;
                        mp_set_number_to_unity(path_q->left_curl);
                    }
                    if (mp_right_type(pp) == mp_open_knot && knottype == mp_open_knot) {
                        mp_right_type(pp) = mp_curl_knot;
                        mp_set_number_to_unity(pp->right_curl);
                    }
                    mp_right_type(path_q) = mp_right_type(pp);
                    mp_knot next = mp_next_knot(pp);
                    if (next != pp) {
                        mp_next_knot(path_q) = next;
                        mp_prev_knot(next) = path_q;
                        mp_next_knot(qq) = path_p;
                        mp_prev_knot(path_p) = qq;
                    }
                    mp_number_clone(path_q->right_x, pp->right_x);
                    mp_number_clone(path_q->right_y, pp->right_y);
                    mp_memory_free(pp);
                    break;
                }
            case mp_just_append_operation:
                {
                    mp_left_type(pp) = mp_explicit_knot;
                    mp_right_type(path_q) = mp_explicit_knot;
                    mp_prev_knot(pp) = path_q;
                    mp_next_knot(path_q) = pp;
                    mp_number_clone(pp->left_x, path_q->x_coord);
                    mp_number_clone(pp->left_y, path_q->y_coord);
                    mp_number_clone(path_q->right_x, pp->x_coord);
                    mp_number_clone(path_q->right_y, pp->y_coord);
                    mp_knotstate(path_q) = mp_knotstate(path_q) == mp_begin_knot ? mp_single_knot : mp_end_knot;
                    mp_knotstate(pp) = mp_begin_knot;
                    path_q = pp;
                    break;
                }
         // case mp_tolerant_concat_operation:
         // case mp_tolerant_append_operation:
        }
        if (qq == pp) {
            qq = path_q;
        }
    } else {
        path_q->closed = 0;
        /*tex
            Plug an opening in |mp_right_type(q)|, if possible.
        */
        if (mp_right_type(path_q) == mp_open_knot && ((mp_left_type(path_q) == mp_curl_knot) || (mp_left_type(path_q) == mp_given_knot))) {
            mp_right_type(path_q) = mp_left_type(path_q);
            mp_number_clone(path_q->right_given, path_q->left_given);
        }
        mp_prev_knot(pp) = path_q;
        mp_next_knot(path_q) = pp;
        mp_number_clone(pp->left_y, y);
        if (knottype != mp_open_knot) {
            mp_number_clone(pp->left_x, x);
            mp_left_type(pp) = (unsigned char) knottype;
        }
    }
    path_q = qq;
    if (cur_cmd >= mp_min_expression_command && cur_cmd <= mp_ampersand_command && ! cycle) {
        goto CONTINUE_PATH;
    }
  FINISH_PATH:
    /*tex
        Choose control points for the path and put the result into |cur_exp|
    */
    if (cycle) {
        if (command == mp_ampersand_command) {
            path_p = path_q;
        }
    } else {
        mp_left_type(path_p) = mp_endpoint_knot;
        if (mp_right_type(path_p) == mp_open_knot) {
            mp_right_type(path_p) = mp_curl_knot;
            mp_set_number_to_unity(path_p->right_curl);
        }
        mp_right_type(path_q) = mp_endpoint_knot;
        if (mp_left_type(path_q) == mp_open_knot) {
            mp_left_type(path_q) = mp_curl_knot;
            mp_set_number_to_unity(path_q->left_curl);
        }
        mp_prev_knot(path_p) = path_q;
        mp_next_knot(path_q) = path_p;
    }
    mp_make_choices(mp, path_p);
    cur_exp_type = mp_path_type;
    mp_set_cur_exp_knot(mp, path_p);
    mp_free_number(x);
    mp_free_number(y);
    return 1;
}

void mp_do_boolean_error(MP mp)
{
    mp_value new_expr;
    memset(&new_expr, 0, sizeof(mp_value));
    mp_new_number(new_expr.data.n);
    mp_set_number_from_boolean(new_expr.data.n, mp_false_operation);
    mp_display_error(mp, NULL);
    mp_back_error(
        mp,
        "Undefined condition will be treated as 'false'",
        "The expression shown above should have had a definite true-or-false value. I'm\n"
        "changing it to 'false'."
    );
    mp_get_x_next(mp);
    mp_flush_cur_exp(mp, new_expr);
    cur_exp_type = mp_boolean_type;
}

/*tex

    Declare miscellaneous procedures that were declared |forward|

*/

void mp_print_capsule(MP mp, mp_node p)
{
    mp_print_char(mp, '(');
    mp_print_exp(mp, p, 0);
    mp_print_char(mp, ')');
}

/*
Here we do whatever is needed to complete \MP's job gracefully on the local operating system. The
code here might come into play after a fatal error; it must therefore consist entirely of \quote
{safe} operations that cannot produce error messages. For example, it would be a mistake to call
|str_room| or |make_string| at this time, because a call on |overflow| might lead to an infinite
loop.

Watch out: we also close all files when we do a subrun (execute) so that's why we have this static
closer.

*/

void mp_close_files(MP mp)
{
    if (mp->read_filenames) {
        for (int k = 0; k < mp->n_of_read_files; k++) {
            if (mp->read_filenames[k] != NULL) {
                (mp->close_file)(mp, mp->read_filehandles[k]);
                mp_memory_free(mp->read_filenames[k]);
                mp->read_filenames[k] = NULL;
            }
        }
    }
    if (mp->write_filenames) {
        for (int k = 0; k < mp->n_of_write_files; k++) {
            if (mp->write_filenames[k] != NULL) {
                (mp->close_file)(mp, mp->write_filehandles[k]);
                mp_memory_free(mp->write_filenames[k]);
                mp->write_filenames[k] = NULL;
            }
        }
    }
    if (mp->term_in != NULL) {
        (mp->close_file)(mp, mp->term_in);
        mp->term_in = NULL;
    }
}

void mp_close_files_and_terminate(MP mp)
{
    if (mp->finished) {
        return;
    } else {
        mp_close_files(mp);
        mp_print_flush_line(mp);
        mp_print_ln(mp);
        mp->finished = 1;
    }
}

/*tex

    We get to the |final_cleanup| routine when |end| or |dump| has been scanned.

*/

void mp_final_cleanup(MP mp)
{
    while (mp->input_ptr > 0) {
        if (token_state) {
            mp_end_token_list(mp);
        } else {
            mp_end_file_reading(mp);
        }
    }
    while (mp->loop_ptr != NULL) {
        mp_stop_iteration(mp);
    }
    if (mp->interaction < mp_silent_mode) {
        while (mp->open_parens > 0) {
            mp_print_string(mp, " )");
            --mp->open_parens;
        }
    }
    while (mp->cond_ptr != NULL) {
        /* |if| or |elseif| or |else| */
        if (mp->if_line != 0) {
            mp_print_format(mp, "(end occurred when %C on line %i was incomplete", mp_fi_or_else_command, mp->cur_if, mp->if_line);
        } else {
            mp_print_format(mp, "(end occurred when %C was incomplete", mp_fi_or_else_command, mp->cur_if);
        }
        mp->if_line = mp->cond_ptr->if_line_field;
        mp->cur_if = mp->cond_ptr->name_type;
        mp->cond_ptr = mp->cond_ptr->link;
    }
    if (mp->history != mp_spotless) {
        if (((mp->history == mp_warning_issued) || (mp->interaction < mp_error_stop_mode))) {
            if (mp->selector == mp_term_and_log_selector) {
                mp->selector = mp_term_only_selector;
                mp_print_nl(mp, "(see the transcript file for additional information)");
                mp->selector = mp_term_and_log_selector;
            }
        }
    }
}

static void mp_initialize_primitives(MP mp)
{
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "tracingtitles",         mp_internal_command,         mp_tracing_titles_internal);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "tracingequations",      mp_internal_command,         mp_tracing_equations_internal);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "tracingcapsules",       mp_internal_command,         mp_tracing_capsules_internal);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "tracingdependencies",   mp_internal_command,         mp_tracing_dependencies_internal);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "tracingchoices",        mp_internal_command,         mp_tracing_choices_internal);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "tracingspecs",          mp_internal_command,         mp_tracing_specs_internal);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "tracingcommands",       mp_internal_command,         mp_tracing_commands_internal);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "tracingrestores",       mp_internal_command,         mp_tracing_restores_internal);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "tracingmacros",         mp_internal_command,         mp_tracing_macros_internal);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "tracingoutput",         mp_internal_command,         mp_tracing_output_internal);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "tracingstats",          mp_internal_command,         mp_tracing_stats_internal);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "tracingonline",         mp_internal_command,         mp_tracing_online_internal);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "year",                  mp_internal_command,         mp_year_internal);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "month",                 mp_internal_command,         mp_month_internal);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "day",                   mp_internal_command,         mp_day_internal);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "time",                  mp_internal_command,         mp_time_internal);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "hour",                  mp_internal_command,         mp_hour_internal);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "minute",                mp_internal_command,         mp_minute_internal);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "charcode",              mp_internal_command,         mp_char_code_internal);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "charwd",                mp_internal_command,         mp_char_wd_internal);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "charht",                mp_internal_command,         mp_char_ht_internal);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "chardp",                mp_internal_command,         mp_char_dp_internal);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "charic",                mp_internal_command,         mp_char_ic_internal);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "pausing",               mp_internal_command,         mp_pausing_internal);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "showstopping",          mp_internal_command,         mp_showstopping_internal);
    mp_primitive(mp, mp_origin_luatex,     mp_legacy_unset,    "texscriptmode",         mp_internal_command,         mp_texscriptmode_internal);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "overloadmode",          mp_internal_command,         mp_overloadmode_internal);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "linejoin",              mp_internal_command,         mp_linejoin_internal);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "linecap",               mp_internal_command,         mp_linecap_internal);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "stacking",              mp_internal_command,         mp_stacking_internal);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "miterlimit",            mp_internal_command,         mp_miterlimit_internal);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "maxbytemappath",        mp_internal_command,         mp_maxbytemappath_internal);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "warningcheck",          mp_internal_command,         mp_warning_check_internal);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "defaultzeroangle",      mp_internal_command,         mp_default_zero_angle_internal);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "truecorners",           mp_internal_command,         mp_true_corners_internal);
    mp_primitive(mp, mp_origin_luatex,     mp_legacy_unset,    "defaultcolormodel",     mp_internal_command,         mp_default_color_model_internal);
    mp_primitive(mp, mp_origin_luatex,     mp_legacy_unset,    "restoreclipcolor",      mp_internal_command,         mp_restore_clip_color_internal);
    mp_primitive(mp, mp_origin_luatex,     mp_legacy_unset,    "numbersystem",          mp_internal_command,         mp_number_system_internal);
    mp_primitive(mp, mp_origin_luatex,     mp_legacy_unset,    "numberprecision",       mp_internal_command,         mp_number_precision_internal);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "jobname",               mp_internal_command,         mp_job_name_internal);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "lessdigits",            mp_internal_command,         mp_less_digits_internal);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "intersectionprecision", mp_internal_command,         mp_intersection_precision_internal);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "jointolerance",         mp_internal_command,         mp_join_tolerance_internal);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "singlequotemode",       mp_internal_command,         mp_single_quote_mode_internal);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "pruneoptions",          mp_internal_command,         mp_prune_options_internal);

    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "..",                    mp_path_join_command,        0);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "--",                    mp_path_connect_command,     0);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "[",                     mp_left_bracket_command,     0);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "]",                     mp_right_bracket_command,    0);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "}",                     mp_right_brace_command,      0);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "{",                     mp_left_brace_command,       0);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    ":",                     mp_colon_command,            0);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    ":=",                    mp_assignment_command,       0);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    ",",                     mp_comma_command,            0);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    ";",                     mp_semicolon_command,        0);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "\\",                    mp_relax_command,            0);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "addto",                 mp_add_to_command,           0);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "atleast",               mp_at_least_command,         0);

    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "controls",              mp_controls_command,         mp_both_controls_code);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "firstcontrol",          mp_controls_command,         mp_first_control_code);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "secondcontrol",         mp_controls_command,         mp_second_control_code);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "curl",                  mp_curl_command,             0);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "delimiters",            mp_delimiters_command,       0);

    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "begingroup",            mp_begin_group_command,      0); if (mp) { mp->bg_loc = cur_sym; }
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "endgroup",              mp_end_group_command,        0); if (mp) { mp->eg_loc = cur_sym; }

    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "everyjob",              mp_every_job_command,        0);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "exitif",                mp_exit_test_command,        0);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "expandafter",           mp_expand_after_command,     0);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "interim",               mp_interim_command,          0);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "let",                   mp_let_command,              0);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "newinternal",           mp_new_internal_command,     0);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "of",                    mp_of_command,               0);

    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "setbyte",               mp_bytemap_command,          mp_bytemap_set_byte_code);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "setbytemapoffset",      mp_bytemap_command,          mp_bytemap_set_offset_code);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "copybytemap",           mp_bytemap_command,          mp_bytemap_copy_code);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "newbytemap",            mp_bytemap_command,          mp_bytemap_new_code);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "setbytemap",            mp_bytemap_command,          mp_bytemap_set_code);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "clipbytemap",           mp_bytemap_command,          mp_bytemap_clip_code);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "reducebytemap",         mp_bytemap_command,          mp_bytemap_reduce_code);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "setbytemapoptions",     mp_bytemap_command,          mp_bytemap_set_options_code);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "resetbytemap",          mp_bytemap_command,          mp_bytemap_reset_code);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "resetbytemaps",         mp_bytemap_command,          mp_bytemap_reset_all_code);

    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "randomseed",            mp_only_set_command,         mp_random_seed_code);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "maxknotpool",           mp_only_set_command,         mp_max_knot_pool_code);

    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "save",                  mp_save_command,             0);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "scantokens",            mp_scan_tokens_command,      0);
    mp_primitive(mp, mp_origin_luatex,     mp_legacy_unset,    "runscript",             mp_runscript_command,        0);
    mp_primitive(mp, mp_origin_luatex,     mp_legacy_unset,    "maketext",              mp_maketext_command,         0);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "shipout",               mp_ship_out_command,         0);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "step",                  mp_step_command,             0);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "str",                   mp_str_command,              0);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "void",                  mp_void_command,             0); /* hidden gem */
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "tension",               mp_tension_command,          0);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "to",                    mp_to_command,               0);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "until",                 mp_until_command,            0);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "within",                mp_within_command,           0);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "write",                 mp_write_command,            0);

    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "btex",                  mp_btex_command,             mp_btex_code);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "verbatimtex",           mp_btex_command,             mp_verbatim_code)  ;

    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "etex",                  mp_etex_command,             0);

    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "def",                   mp_macro_def_command,        mp_def_code);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "vardef",                mp_macro_def_command,        mp_var_def_code);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "primarydef",            mp_macro_def_command,        mp_primary_def_code);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "secondarydef",          mp_macro_def_command,        mp_secondary_def_code);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "tertiarydef",           mp_macro_def_command,        mp_tertiary_def_code);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "enddef",                mp_macro_def_command,        mp_end_def_code);

    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "for",                   mp_iteration_command,        mp_start_for_code);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "forsuffixes",           mp_iteration_command,        mp_start_forsuffixes_code);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "forever",               mp_iteration_command,        mp_start_forever_code);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "endfor",                mp_iteration_command,        mp_end_for_code);

    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "quote",                 mp_macro_special_command,    mp_macro_quote_code); /* hidden gem */
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "#@",                    mp_macro_special_command,    mp_macro_prefix_code);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "@",                     mp_macro_special_command,    mp_macro_at_code);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "@#",                    mp_macro_special_command,    mp_macro_suffix_code);

    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "expr",                  mp_parameter_commmand,       mp_expr_parameter);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "suffix",                mp_parameter_commmand,       mp_suffix_parameter);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "text",                  mp_parameter_commmand,       mp_text_parameter);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "primary",               mp_parameter_commmand,       mp_primary_macro);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "secondary",             mp_parameter_commmand,       mp_secondary_macro);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "tertiary",              mp_parameter_commmand,       mp_tertiary_macro);

    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "input",                 mp_input_command,            mp_input_code);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "endinput",              mp_input_command,            mp_end_input_code);

    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "if",                    mp_if_test_command,          mp_if_code);

    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "fi",                    mp_fi_or_else_command,       mp_fi_code);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "else",                  mp_fi_or_else_command,       mp_else_code);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "elseif",                mp_fi_or_else_command,       mp_else_if_code);

    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "true",                  mp_nullary_command,          mp_true_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "false",                 mp_nullary_command,          mp_false_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "nullpicture",           mp_nullary_command,          mp_null_picture_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "nullpen",               mp_nullary_command,          mp_null_pen_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "readstring",            mp_nullary_command,          mp_read_string_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "pencircle",             mp_nullary_command,          mp_pen_circle_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "normaldeviate",         mp_nullary_command,          mp_normal_deviate_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "pathpoint",             mp_nullary_command,          mp_path_point_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "pathprecontrol",        mp_nullary_command,          mp_path_precontrol_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "pathpostcontrol",       mp_nullary_command,          mp_path_postcontrol_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "pathdirection",         mp_nullary_command,          mp_path_direction_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "pathunitdirection",     mp_nullary_command,          mp_path_unit_direction_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "lastxy",                mp_nullary_command,          mp_last_xy_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "lastx",                 mp_nullary_command,          mp_last_x_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "lasty",                 mp_nullary_command,          mp_last_y_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "previousxy",            mp_nullary_command,          mp_previous_xy_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "previousx",             mp_nullary_command,          mp_previous_x_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "previousy",             mp_nullary_command,          mp_previous_y_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "pathstate",             mp_nullary_command,          mp_path_state_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "pathindex",             mp_nullary_command,          mp_path_index_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "pathlastindex",         mp_nullary_command,          mp_path_lastindex_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "pathlength",            mp_nullary_command,          mp_path_length_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "pathfirst",             mp_nullary_command,          mp_path_first_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "pathlast",              mp_nullary_command,          mp_path_last_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "pathxpart",             mp_nullary_command,          mp_path_xpart_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "pathypart",             mp_nullary_command,          mp_path_ypart_operation);
    mp_primitive(mp, mp_origin_luatex,     mp_legacy_unset,    "mpversion",             mp_nullary_command,          mp_version_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "iteratorindex",         mp_nullary_command,          mp_iterator_index_operation);

    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "readfrom",              mp_unary_command,            mp_read_from_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "closefrom",             mp_unary_command,            mp_close_from_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "odd",                   mp_unary_command,            mp_odd_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "known",                 mp_unary_command,            mp_known_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "unknown",               mp_unary_command,            mp_unknown_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "not",                   mp_unary_command,            mp_not_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "decimal",               mp_unary_command,            mp_decimal_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "reverse",               mp_unary_command,            mp_reverse_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "uncycle",               mp_unary_command,            mp_uncycle_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "singularity",           mp_unary_command,            mp_singularity_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "makepath",              mp_unary_command,            mp_make_path_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "makepen",               mp_unary_command,            mp_make_pen_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "makenep",               mp_unary_command,            mp_make_nep_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "convexed",              mp_unary_command,            mp_convexed_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "uncontrolled",          mp_unary_command,            mp_uncontrolled_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "oct",                   mp_unary_command,            mp_oct_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "hex",                   mp_unary_command,            mp_hex_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "ASCII",                 mp_unary_command,            mp_ASCII_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "char",                  mp_unary_command,            mp_char_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "segments",              mp_unary_command,            mp_segments_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "prunesingularities",    mp_unary_command,            mp_prune_singularities_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "length",                mp_unary_command,            mp_length_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "nolength",              mp_unary_command,            mp_no_length_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "firstpoint",            mp_unary_command,            mp_first_point_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "firstprecontrol",       mp_unary_command,            mp_first_pre_control_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "firstpostcontrol",      mp_unary_command,            mp_first_post_control_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "firstdirection",        mp_unary_command,            mp_first_direction_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "firstunitdirection",    mp_unary_command,            mp_first_unit_direction_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "lastpoint",             mp_unary_command,            mp_last_point_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "lastprecontrol",        mp_unary_command,            mp_last_pre_control_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "lastpostcontrol",       mp_unary_command,            mp_last_post_control_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "lastdirection",         mp_unary_command,            mp_last_direction_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "lastunitdirection",     mp_unary_command,            mp_last_unit_direction_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "turningnumber",         mp_unary_command,            mp_turning_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "xpart",                 mp_unary_command,            mp_x_part_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "ypart",                 mp_unary_command,            mp_y_part_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "zpart",                 mp_unary_command,            mp_z_part_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "wpart",                 mp_unary_command,            mp_w_part_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "xxpart",                mp_unary_command,            mp_xx_part_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "xypart",                mp_unary_command,            mp_xy_part_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "yxpart",                mp_unary_command,            mp_yx_part_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "yypart",                mp_unary_command,            mp_yy_part_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "redpart",               mp_unary_command,            mp_red_part_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "greenpart",             mp_unary_command,            mp_green_part_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "bluepart",              mp_unary_command,            mp_blue_part_operation);
    mp_primitive(mp, mp_origin_luatex,     mp_legacy_unset,    "cyanpart",              mp_unary_command,            mp_cyan_part_operation);
    mp_primitive(mp, mp_origin_luatex,     mp_legacy_unset,    "magentapart",           mp_unary_command,            mp_magenta_part_operation);
    mp_primitive(mp, mp_origin_luatex,     mp_legacy_unset,    "yellowpart",            mp_unary_command,            mp_yellow_part_operation);
    mp_primitive(mp, mp_origin_luatex,     mp_legacy_unset,    "blackpart",             mp_unary_command,            mp_black_part_operation);
    mp_primitive(mp, mp_origin_luatex,     mp_legacy_unset,    "greypart",              mp_unary_command,            mp_grey_part_operation);
    mp_primitive(mp, mp_origin_luatex,     mp_legacy_unset,    "colormodel",            mp_unary_command,            mp_color_model_operation);
    mp_primitive(mp, mp_origin_luatex,     mp_legacy_unset,    "prescriptpart",         mp_unary_command,            mp_prescript_part_operation);
    mp_primitive(mp, mp_origin_luatex,     mp_legacy_unset,    "postscriptpart",        mp_unary_command,            mp_postscript_part_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "stackingpart",          mp_unary_command,            mp_stacking_part_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "pathpart",              mp_unary_command,            mp_path_part_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "penpart",               mp_unary_command,            mp_pen_part_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "dashpart",              mp_unary_command,            mp_dash_part_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "sqrt",                  mp_unary_command,            mp_sqrt_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "knownnorm",             mp_unary_command,            mp_norm_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "mexp",                  mp_unary_command,            mp_m_exp_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "mlog",                  mp_unary_command,            mp_m_log_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "sind",                  mp_unary_command,            mp_sin_d_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "cosd",                  mp_unary_command,            mp_cos_d_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "floor",                 mp_unary_command,            mp_floor_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "knownnormalize",        mp_unary_command,            mp_normalize_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "uniformdeviate",        mp_unary_command,            mp_uniform_deviate_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "llcorner",              mp_unary_command,            mp_ll_corner_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "lrcorner",              mp_unary_command,            mp_lr_corner_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "ulcorner",              mp_unary_command,            mp_ul_corner_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "urcorner",              mp_unary_command,            mp_ur_corner_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "corners",               mp_unary_command,            mp_corners_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "centerof",              mp_unary_command,            mp_center_of_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "centerofmass",          mp_unary_command,            mp_center_of_mass_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "xrange",                mp_unary_command,            mp_x_range_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "yrange",                mp_unary_command,            mp_y_range_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "deltapoint",            mp_unary_command,            mp_delta_point_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "deltaprecontrol",       mp_unary_command,            mp_delta_precontrol_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "deltapostcontrol",      mp_unary_command,            mp_delta_postcontrol_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "deltadirection",        mp_unary_command,            mp_delta_direction_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "deltaunitdirection",    mp_unary_command,            mp_delta_unit_direction_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "deltaarclength",        mp_unary_command,            mp_delta_arclength_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "deltaiteratorindex",    mp_unary_command,            mp_delta_iterator_index_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "arclength",             mp_unary_command,            mp_arc_length_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "angle",                 mp_unary_command,            mp_angle_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "stroked",               mp_unary_command,            mp_stroked_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "filled",                mp_unary_command,            mp_filled_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "clipped",               mp_unary_command,            mp_clipped_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "grouped",               mp_unary_command,            mp_grouped_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "bounded",               mp_unary_command,            mp_bounded_operation);

    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "cycle",                 mp_cycle_command,            mp_cycle_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "recycle",               mp_cycle_command,            mp_recycle_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "nocycle",               mp_cycle_command,            mp_no_cycle_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "xrelative",             mp_cycle_command,            mp_x_relative_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "yrelative",             mp_cycle_command,            mp_y_relative_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "xyrelative",            mp_cycle_command,            mp_xy_relative_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "xabsolute",             mp_cycle_command,            mp_x_absolute_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "yabsolute",             mp_cycle_command,            mp_y_absolute_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "xyabsolute",            mp_cycle_command,            mp_xy_absolute_operation);

    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "+",                     mp_plus_or_minus_command,    mp_plus_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "-",                     mp_plus_or_minus_command,    mp_minus_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "/",                     mp_slash_command,            mp_over_operation);

    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "*",                     mp_secondary_binary_command, mp_times_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "^",                     mp_secondary_binary_command, mp_power_operation);

    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "++",                    mp_tertiary_binary_command,  mp_pythag_add_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "+-+",                   mp_tertiary_binary_command,  mp_pythag_sub_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "or",                    mp_tertiary_binary_command,  mp_or_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "knowndotprod",          mp_tertiary_binary_command,  mp_dotprod_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "knowncrossprod",        mp_tertiary_binary_command,  mp_crossprod_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "knowndiv",              mp_tertiary_binary_command,  mp_div_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "knownmod",              mp_tertiary_binary_command,  mp_mod_operation);

    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "and",                   mp_and_command,              mp_and_operation);

    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "<",                     mp_primary_binary_command,   mp_less_than_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "<=",                    mp_primary_binary_command,   mp_less_or_equal_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    ">",                     mp_primary_binary_command,   mp_greater_than_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    ">=",                    mp_primary_binary_command,   mp_greater_or_equal_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "<>",                    mp_primary_binary_command,   mp_unequal_operation);

    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "=",                     mp_equals_command,           mp_equal_operation);

    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "substring",             mp_of_binary_command,        mp_substring_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "subpath",               mp_of_binary_command,        mp_subpath_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "segment",               mp_of_binary_command,        mp_segment_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "directiontime",         mp_of_binary_command,        mp_direction_time_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "point",                 mp_of_binary_command,        mp_point_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "precontrol",            mp_of_binary_command,        mp_precontrol_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "postcontrol",           mp_of_binary_command,        mp_postcontrol_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "direction",             mp_of_binary_command,        mp_direction_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "unitdirection",         mp_of_binary_command,        mp_unit_direction_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "penoffset",             mp_of_binary_command,        mp_pen_offset_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "arctime",               mp_of_binary_command,        mp_arc_time_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "arcpoint",              mp_of_binary_command,        mp_arc_point_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "arcpointlist",          mp_of_binary_command,        mp_arc_point_list_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "subarclength",          mp_of_binary_command,        mp_subarc_length_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "bytevalue",             mp_of_binary_command,        mp_bytemap_value_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "bytefound",             mp_of_binary_command,        mp_bytemap_found_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "bytepath",              mp_of_binary_command,        mp_bytemap_path_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "bytemapbounds",         mp_of_binary_command,        mp_bytemap_bounds_operation);

    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "&",                     mp_ampersand_command,        mp_concat_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "&&",                    mp_ampersand_command,        mp_just_append_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "&&&",                   mp_ampersand_command,        mp_tolerant_concat_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "&&&&",                  mp_ampersand_command,        mp_tolerant_append_operation);

    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "rotated",               mp_secondary_binary_command, mp_rotated_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "slanted",               mp_secondary_binary_command, mp_slanted_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "scaled",                mp_secondary_binary_command, mp_scaled_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "shifted",               mp_secondary_binary_command, mp_shifted_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "transformed",           mp_secondary_binary_command, mp_transformed_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "xscaled",               mp_secondary_binary_command, mp_x_scaled_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "yscaled",               mp_secondary_binary_command, mp_y_scaled_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "zscaled",               mp_secondary_binary_command, mp_z_scaled_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "xyscaled",              mp_secondary_binary_command, mp_xy_scaled_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "xshifted",              mp_secondary_binary_command, mp_x_shifted_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "yshifted",              mp_secondary_binary_command, mp_y_shifted_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "bytemapscaled",         mp_secondary_binary_command, mp_bytemap_scaled_operation);

    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "intersectiontimes",     mp_tertiary_binary_command,  mp_intertimes_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "intersectiontimeslist", mp_tertiary_binary_command,  mp_intertimes_list_operation);

    mp_primitive(mp, mp_origin_luatex,     mp_legacy_unset,    "envelope",              mp_of_binary_command,        mp_envelope_operation);
    mp_primitive(mp, mp_origin_luatex,     mp_legacy_unset,    "boundingpath",          mp_of_binary_command,        mp_boundingpath_operation);

    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "numeric",               mp_type_name_command,        mp_numeric_type_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "string",                mp_type_name_command,        mp_string_type_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "boolean",               mp_type_name_command,        mp_boolean_type_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "path",                  mp_type_name_command,        mp_path_type_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "pen",                   mp_type_name_command,        mp_pen_type_operation);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "nep",                   mp_type_name_command,        mp_nep_type_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "picture",               mp_type_name_command,        mp_picture_type_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "transform",             mp_type_name_command,        mp_transform_type_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "color",                 mp_type_name_command,        mp_color_type_operation);
    mp_primitive(mp, mp_origin_luatex,     mp_legacy_unset,    "rgbcolor",              mp_type_name_command,        mp_color_type_operation);
    mp_primitive(mp, mp_origin_luatex,     mp_legacy_unset,    "cmykcolor",             mp_type_name_command,        mp_cmykcolor_type_operation);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "pair",                  mp_type_name_command,        mp_pair_type_operation);

    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "end",                   mp_stop_command,             mp_end_code);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "dump",                  mp_stop_command,             mp_dump_code);

    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "batchmode",             mp_mode_command,             mp_batch_mode);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "nonstopmode",           mp_mode_command,             mp_nonstop_mode);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "scrollmode",            mp_mode_command,             mp_scroll_mode);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "errorstopmode",         mp_mode_command,             mp_error_stop_mode);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "silentmode",            mp_mode_command,             mp_silent_mode);

    mp_primitive(mp, mp_origin_unset,      mp_legacy_language, "inner",                 mp_protection_command,       mp_inner_protection_code);
    mp_primitive(mp, mp_origin_unset,      mp_legacy_language, "outer",                 mp_protection_command,       mp_outer_protection_code);

    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "setproperty",           mp_property_command,         1);

    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "showtoken",             mp_show_command,             mp_show_token_code);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "showstats",             mp_show_command,             mp_show_stats_code);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "show",                  mp_show_command,             mp_show_code);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "showvariable",          mp_show_command,             mp_show_var_code);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "showdependencies",      mp_show_command,             mp_show_dependencies_code);

    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "doublepath",            mp_thing_to_add_command,     mp_add_double_path_code);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "contour",               mp_thing_to_add_command,     mp_add_contour_code);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "also",                  mp_thing_to_add_command,     mp_add_also_code);

    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "withpen",               mp_with_option_command,      mp_with_pen_code);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "dashed",                mp_with_option_command,      mp_with_dashed_code);
    mp_primitive(mp, mp_origin_luatex,     mp_legacy_unset,    "withprescript",         mp_with_option_command,      mp_with_pre_script_code);
    mp_primitive(mp, mp_origin_luatex,     mp_legacy_unset,    "withpostscript",        mp_with_option_command,      mp_with_post_script_code);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "withnestedprescript",   mp_with_option_command,      mp_with_nested_pre_script_code);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "withnestedpostscript",  mp_with_option_command,      mp_with_nested_post_script_code);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "withstacking",          mp_with_option_command,      mp_with_stacking_code);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "withlinecap",           mp_with_option_command,      mp_with_linecap_code);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "withlinejoin",          mp_with_option_command,      mp_with_linejoin_code);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "withmiterlimit",        mp_with_option_command,      mp_with_miterlimit_code);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "withoutcolor",          mp_with_option_command,      mp_with_no_model_code);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "withgreyscale",         mp_with_option_command,      mp_with_grey_model_code);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "withcolor",             mp_with_option_command,      mp_with_uninitialized_model_code);
    mp_primitive(mp, mp_origin_luatex,     mp_legacy_unset,    "withrgbcolor",          mp_with_option_command,      mp_with_rgb_model_code);
    mp_primitive(mp, mp_origin_luatex,     mp_legacy_unset,    "withcmykcolor",         mp_with_option_command,      mp_with_cmyk_model_code);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "withcurvature",         mp_with_option_command,      mp_with_curvature_code);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "withaccuracy",          mp_with_option_command,      mp_with_accuracy_code);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "withmesh",              mp_with_option_command,      mp_with_mesh_code);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "withbytemap",           mp_with_option_command,      mp_with_bytemap_code);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "withmaskmap",           mp_with_option_command,      mp_with_maskmap_code);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "withnothing",           mp_with_option_command,      mp_with_nothing_code);

    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "clip",                  mp_bounds_command,           mp_start_clip_node_type);
    mp_primitive(mp, mp_origin_luametatex, mp_legacy_unset,    "setgroup",              mp_bounds_command,           mp_start_group_node_type);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "setbounds",             mp_bounds_command,           mp_start_bounds_node_type);

    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "message",               mp_message_command,          mp_normal_message_code);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "errmessage",            mp_message_command,          mp_error_message_code);
    mp_primitive(mp, mp_origin_metapost,   mp_legacy_unset,    "errhelp",               mp_message_command,          mp_error_help_code);

    /* These are only registered for documentation purposes. */

    mp_primitive(mp, mp_origin_metapost, mp_legacy_font,   "tracinglostchars", mp_undefined_command, 0);
    mp_primitive(mp, mp_origin_metapost, mp_legacy_font,   "charexists",       mp_undefined_command, 0);
    mp_primitive(mp, mp_origin_metapost, mp_legacy_font,   "charext",          mp_undefined_command, 0);
    mp_primitive(mp, mp_origin_luatex,   mp_legacy_font,   "glyph",            mp_undefined_command, 0);
    mp_primitive(mp, mp_origin_metapost, mp_legacy_font,   "kern",             mp_undefined_command, 0);
    mp_primitive(mp, mp_origin_metapost, mp_legacy_font,   "boundarychar",     mp_undefined_command, 0);
    mp_primitive(mp, mp_origin_metapost, mp_legacy_font,   "designsize",       mp_undefined_command, 0);
    mp_primitive(mp, mp_origin_metapost, mp_legacy_font,   "fontmaking",       mp_undefined_command, 0);
    mp_primitive(mp, mp_origin_metapost, mp_legacy_font,   "charlist",         mp_undefined_command, 0);
    mp_primitive(mp, mp_origin_metapost, mp_legacy_font,   "ligtable",         mp_undefined_command, 0);
    mp_primitive(mp, mp_origin_metapost, mp_legacy_font,   "extensible",       mp_undefined_command, 0);
    mp_primitive(mp, mp_origin_metapost, mp_legacy_font,   "headerbyte",       mp_undefined_command, 0);
    mp_primitive(mp, mp_origin_metapost, mp_legacy_font,   "fontdimen",        mp_undefined_command, 0);
    mp_primitive(mp, mp_origin_metapost, mp_legacy_font,   "skipto",           mp_undefined_command, 0);
    mp_primitive(mp, mp_origin_metapost, mp_legacy_font,   "::",               mp_undefined_command, 0);
    mp_primitive(mp, mp_origin_metapost, mp_legacy_font,   "||:",              mp_undefined_command, 0);
    mp_primitive(mp, mp_origin_metapost, mp_legacy_font,   "=:",               mp_undefined_command, 0);
    mp_primitive(mp, mp_origin_metapost, mp_legacy_font,   "=:|",              mp_undefined_command, 0);
    mp_primitive(mp, mp_origin_metapost, mp_legacy_font,   "=:|>",             mp_undefined_command, 0);
    mp_primitive(mp, mp_origin_metapost, mp_legacy_font,   "|=:",              mp_undefined_command, 0);
    mp_primitive(mp, mp_origin_metapost, mp_legacy_font,   "|=:>",             mp_undefined_command, 0);
    mp_primitive(mp, mp_origin_metapost, mp_legacy_font,   "|=:|",             mp_undefined_command, 0);
    mp_primitive(mp, mp_origin_metapost, mp_legacy_font,   "|=:|>",            mp_undefined_command, 0);
    mp_primitive(mp, mp_origin_metapost, mp_legacy_font,   "|=:|>>",           mp_undefined_command, 0);

    mp_primitive(mp, mp_origin_metapost, mp_legacy_text,   "fontpart",         mp_undefined_command, 0);
    mp_primitive(mp, mp_origin_metapost, mp_legacy_text,   "textual",          mp_undefined_command, 0);
    mp_primitive(mp, mp_origin_metapost, mp_legacy_text,   "textpart",         mp_undefined_command, 0);
    mp_primitive(mp, mp_origin_metapost, mp_legacy_text,   "infont",           mp_undefined_command, 0);
    mp_primitive(mp, mp_origin_metapost, mp_legacy_text,   "fontsize",         mp_undefined_command, 0);
    mp_primitive(mp, mp_origin_metapost, mp_legacy_text ,  "mpxbreak",         mp_undefined_command, 0);

    mp_primitive(mp, mp_origin_metapost, mp_legacy_output, "special",          mp_undefined_command, 0);
    mp_primitive(mp, mp_origin_luatex,   mp_legacy_output, "fontmapfile",      mp_undefined_command, 0);
    mp_primitive(mp, mp_origin_luatex,   mp_legacy_output, "fontmapline",      mp_undefined_command, 0);
    mp_primitive(mp, mp_origin_metapost, mp_legacy_output, "prologues",        mp_undefined_command, 0);
    mp_primitive(mp, mp_origin_luatex,   mp_legacy_output, "mpprocset",        mp_undefined_command, 0);
    mp_primitive(mp, mp_origin_luatex,   mp_legacy_output, "troffmode",        mp_undefined_command, 0);
    mp_primitive(mp, mp_origin_luatex,   mp_legacy_output, "outputtemplate",   mp_undefined_command, 0);
    mp_primitive(mp, mp_origin_luatex,   mp_legacy_output, "outputfilename",   mp_undefined_command, 0);
    mp_primitive(mp, mp_origin_luatex,   mp_legacy_output, "filenametemplate", mp_undefined_command, 0);
    mp_primitive(mp, mp_origin_luatex,   mp_legacy_output, "hppp",             mp_undefined_command, 0);
    mp_primitive(mp, mp_origin_luatex,   mp_legacy_output, "vppp",             mp_undefined_command, 0);

 /* mp_primitive(mp, mp_origin_metapost, mp_legacy_unset, "interval_get_left_endpoint",  mp_undefined_command, 0); */
 /* mp_primitive(mp, mp_origin_metapost, mp_legacy_unset, "interval_get_right_endpoint", mp_undefined_command, 0); */
 /* mp_primitive(mp, mp_origin_metapost, mp_legacy_unset, "interval_set",                mp_undefined_command, 0); */

    if (mp) {

        mp->frozen_left_bracket    = mp_frozen_primitive(mp, "[",              mp_left_bracket_command,    0);
        mp->frozen_colon           = mp_frozen_primitive(mp, ":",              mp_colon_command,           0);
        mp->frozen_semicolon       = mp_frozen_primitive(mp, ";",              mp_semicolon_command,       0);
        mp->frozen_end_group       = mp_frozen_primitive(mp, "endgroup",       mp_end_group_command,       0);
        mp->frozen_etex            = mp_frozen_primitive(mp, "etex",           mp_etex_command,            0);
        mp->frozen_end_def         = mp_frozen_primitive(mp, "enddef",         mp_macro_def_command,       mp_end_def_code);
        mp->frozen_end_for         = mp_frozen_primitive(mp, "endfor",         mp_iteration_command,       mp_end_for_code);
        mp->frozen_fi              = mp_frozen_primitive(mp, "fi",             mp_fi_or_else_command,      mp_fi_code);
        mp->frozen_slash           = mp_frozen_primitive(mp, "/",              mp_slash_command,           mp_over_operation);
        mp->frozen_dump            = mp_frozen_primitive(mp, "dump",           mp_stop_command,            mp_dump_code);

        mp->frozen_bad_vardef      = mp_frozen_primitive(mp, "a bad variable", mp_tag_command,             0);
        mp->frozen_right_delimiter = mp_frozen_primitive(mp, ")",              mp_right_delimiter_command, 0);
        mp->frozen_inaccessible    = mp_frozen_primitive(mp, " INACCESSIBLE",  mp_tag_command,             0);
        mp->frozen_undefined       = mp_frozen_primitive(mp, " UNDEFINED",     mp_tag_command,             0);

        mp->frozen_repeat_loop     = mp_frozen_primitive(mp, " ENDFOR",        mp_repeat_loop_command,     0);

    }

    primitives_set = 1;
}

int mp_n_of_primitives(void)
{
    if (! primitives_set) {
        mp_initialize_primitives(NULL);
    }
    return n_of_primitives;
}

mp_primitive_data mp_get_primitive_data(int i)
{
    if (! primitives_set) {
        mp_initialize_primitives(NULL);
    }
    if (i >= 1 && i <= n_of_primitives) {
        return primitivedata[i-1];
    } else {
        return (mp_primitive_data) { .name = NULL, .command = 0, .operation = 0 };
    }
}

static void mp_initialize_tables(MP mp)
{
    /*tex
        There are quite some (formally global) variables that keep the current state. They are
        kept local per instance and we do need to initialize them.
    */

    mp_new_number(mp->txx);
    mp_new_number(mp->txy);
    mp_new_number(mp->tyx);
    mp_new_number(mp->tyy);
    mp_new_number(mp->tx);
    mp_new_number(mp->ty);

    mp_new_fraction(mp->st);
    mp_new_fraction(mp->ct);
    mp_new_fraction(mp->sf);
    mp_new_fraction(mp->cf);

    for (int i = 0; i <= mp_y_code; i++) {
        mp_new_number(mp->bbmin[i]);
        mp_new_number(mp->bbmax[i]);
    }

    mp_new_number(mp->cur_x);
    mp_new_number(mp->cur_y);

    mp_new_number_clone(mp->last_x, mp_zero_t);
    mp_new_number_clone(mp->last_y, mp_zero_t);
    mp_new_number_clone(mp->previous_x, mp_zero_t);
    mp_new_number_clone(mp->previous_y, mp_zero_t);

    mp_new_number(mp->cur_t);
    mp_new_number(mp->cur_tt);
    mp_new_number(mp->max_t);
    mp_new_number(mp->delx);
    mp_new_number(mp->dely);
    mp_new_number(mp->appr_t);
    mp_new_number(mp->appr_tt);

    for (int i = 0; i < mp_proto_dependent_type + 1; i++) {
        mp_new_number(mp->max_c[i]);
    }

    /*tex
        A few simple integers:
    */

    mp->serial_no = 0;

    /*tex
        So called internal variables:
    */

    mp_number_clone(internal_value(mp_default_color_model_internal),mp_unity_t);
    mp_number_multiply_int(internal_value(mp_default_color_model_internal), mp_rgb_model); /* two_t */
 // mp_number_clone(internal_value(mp_default_color_model_internal),mp_two_t);
    mp_number_clone(internal_value(mp_restore_clip_color_internal), mp_unity_t);
    mp_number_clone(internal_value(mp_number_precision_internal), mp_precision_default);
    mp_number_clone(internal_value(mp_texscriptmode_internal), mp_unity_t);
    mp_number_clone(internal_value(mp_overloadmode_internal), mp_zero_t);
    mp_number_clone(internal_value(mp_less_digits_internal), mp_zero_t);
    mp_number_clone(internal_value(mp_intersection_precision_internal), mp_two_t);
    mp_number_clone(internal_value(mp_join_tolerance_internal), mp_zero_t);
    mp_number_clone(internal_value(mp_default_zero_angle_internal), mp_negative_one_eighty_deg_t);
    mp_set_number_from_int(internal_value(mp_maxbytemappath_internal), bytemap_path_max_k);

    set_internal_string(mp_number_system_internal, mp_intern(mp, "scaled"));

    set_internal_name(mp_tracing_titles_internal,         mp_strdup("tracingtitles"));
    set_internal_name(mp_tracing_equations_internal,      mp_strdup("tracingequations"));
    set_internal_name(mp_tracing_capsules_internal,       mp_strdup("tracingcapsules"));
    set_internal_name(mp_tracing_dependencies_internal,   mp_strdup("tracingdependencies"));
    set_internal_name(mp_tracing_choices_internal,        mp_strdup("tracingchoices"));
    set_internal_name(mp_tracing_specs_internal,          mp_strdup("tracingspecs"));
    set_internal_name(mp_tracing_commands_internal,       mp_strdup("tracingcommands"));
    set_internal_name(mp_tracing_restores_internal,       mp_strdup("tracingrestores"));
    set_internal_name(mp_tracing_macros_internal,         mp_strdup("tracingmacros"));
    set_internal_name(mp_tracing_output_internal,         mp_strdup("tracingoutput"));
    set_internal_name(mp_tracing_stats_internal,          mp_strdup("tracingstats"));
    set_internal_name(mp_tracing_online_internal,         mp_strdup("tracingonline"));
    set_internal_name(mp_year_internal,                   mp_strdup("year"));
    set_internal_name(mp_month_internal,                  mp_strdup("month"));
    set_internal_name(mp_day_internal,                    mp_strdup("day"));
    set_internal_name(mp_time_internal,                   mp_strdup("time"));
    set_internal_name(mp_hour_internal,                   mp_strdup("hour"));
    set_internal_name(mp_minute_internal,                 mp_strdup("minute"));
    set_internal_name(mp_char_code_internal,              mp_strdup("charcode"));
    set_internal_name(mp_char_wd_internal,                mp_strdup("charwd"));
    set_internal_name(mp_char_ht_internal,                mp_strdup("charht"));
    set_internal_name(mp_char_dp_internal,                mp_strdup("chardp"));
    set_internal_name(mp_char_ic_internal,                mp_strdup("charic"));
    set_internal_name(mp_pausing_internal,                mp_strdup("pausing")); /* dummy */
    set_internal_name(mp_showstopping_internal,           mp_strdup("showstopping"));
    set_internal_name(mp_texscriptmode_internal,          mp_strdup("texscriptmode"));
    set_internal_name(mp_overloadmode_internal,           mp_strdup("overloadmode"));
    set_internal_name(mp_linejoin_internal,               mp_strdup("linejoin"));
    set_internal_name(mp_linecap_internal,                mp_strdup("linecap"));
    set_internal_name(mp_stacking_internal,               mp_strdup("stacking"));
    set_internal_name(mp_miterlimit_internal,             mp_strdup("miterlimit"));
    set_internal_name(mp_maxbytemappath_internal,         mp_strdup("maxbytemappath"));
    set_internal_name(mp_warning_check_internal,          mp_strdup("warningcheck"));
    set_internal_name(mp_default_zero_angle_internal,     mp_strdup("defaultzeroangle"));
    set_internal_name(mp_true_corners_internal,           mp_strdup("truecorners"));
    set_internal_name(mp_default_color_model_internal,    mp_strdup("defaultcolormodel"));
    set_internal_name(mp_restore_clip_color_internal,     mp_strdup("restoreclipcolor"));
    set_internal_name(mp_job_name_internal,               mp_strdup("jobname"));
    set_internal_name(mp_number_system_internal,          mp_strdup("numbersystem"));
    set_internal_name(mp_number_precision_internal,       mp_strdup("numberprecision"));
    set_internal_name(mp_less_digits_internal,            mp_strdup("lessdigits"));
    set_internal_name(mp_intersection_precision_internal, mp_strdup("intersectionprecision"));
    set_internal_name(mp_join_tolerance_internal,         mp_strdup("jointolerance"));
    set_internal_name(mp_single_quote_mode_internal,      mp_strdup("singlequotemode"));
    set_internal_name(mp_prune_options_internal,          mp_strdup("pruneoptions"));

    /*tex
        Relatively siumple initializations:
    */

    mp->spec_head      = mp_new_symbolic_node(mp);
    mp->temp_head      = mp_new_symbolic_node(mp);
    mp->hold_head      = mp_new_symbolic_node(mp);
    mp->id_lookup_test = mp_new_symbols_entry(mp, NULL, 0);
    mp->end_attr       = (mp_node) mp_get_attribute_node(mp);
    mp->null_dash      = mp_new_dash_node(mp);
    mp->cur_mod_       = mp_new_symbolic_node(mp);

    /*tex
        More sophisticated initializations:
    */

    mp_set_hashloc(mp->end_attr, (mp_symbol)-1);
    mp_set_parent((mp_value_node) mp->end_attr, NULL);

    mp->dep_head = mp_get_dep_node(mp, 0); /* 8 */
    mp_set_link(mp->dep_head, mp->dep_head);
    mp_set_prev_dep(mp->dep_head, mp->dep_head);
    mp_set_dep_info(mp->dep_head, NULL);
    mp_set_dep_list(mp->dep_head, NULL);

    mp->bad_vardef = mp_new_value_node(mp);
    mp->bad_vardef->name_type = mp_root_operation;
    mp_set_value_sym(mp->bad_vardef, mp->frozen_bad_vardef);

    mp->temp_val = mp_new_value_node(mp);
    mp->temp_val->name_type = mp_capsule_operation;

    mp->inf_val = mp_new_value_node(mp);
    mp_set_value_number(mp->inf_val, mp_fraction_four_t);

    mp->zero_val = mp_new_value_node(mp);
    mp_set_value_number(mp->zero_val, mp_zero_t);
}

/*tex

For the retargetable math library, we need to have a pointer, at least. Switching to also passing
pointers for the origins made the \LUAMETATEX\ binary go down from 3061799 bytes to 2960091 bytes
(mid May 2022).

We have a few more helpers for cloning: |negated| and |abs| because these happen often and it saves
some lines of code in already long functions. This procedure gets things started properly.

*/

MP mp_initialize(MP_options *opt)
{
    if (! opt || ! opt->job_name || ! *(opt->job_name)) {
        return NULL;
    }
    MP mp = mp_new_instance();
    if (! mp) {
        return NULL;
    }
    if (setjmp(*(mp->jump_buffer)) != 0) {
        mp_free_instance(mp);
        return NULL;
    }
    mp->job_name        = mp_strdup(opt->job_name);
    mp->userdata        = opt->userdata;
    /* */
    mp->find_file       = opt->find_file       ? opt->find_file       : mp_find_file      ;
    mp->open_file       = opt->open_file       ? opt->open_file       : mp_open_file      ;
    mp->close_file      = opt->close_file      ? opt->close_file      : mp_close_file     ;
    mp->read_file       = opt->read_file       ? opt->read_file       : mp_read_file      ;
    mp->write_file      = opt->write_file      ? opt->write_file      : mp_write_file     ;
    mp->shipout_backend = opt->shipout_backend ? opt->shipout_backend : mp_shipout_backend;
    mp->run_script      = opt->run_script      ? opt->run_script      : mp_run_script     ;
    mp->run_internal    = opt->run_internal    ? opt->run_internal    : mp_run_internal   ;
    mp->run_logger      = opt->run_logger      ? opt->run_logger      : mp_run_logger     ;
    mp->run_overload    = opt->run_overload    ? opt->run_overload    : mp_run_overload   ;
    mp->run_error       = opt->run_error       ? opt->run_error       : mp_run_error      ;
    mp->run_warning     = opt->run_warning     ? opt->run_warning     : mp_run_warning    ;
    mp->run_status      = opt->run_status      ? opt->run_status      : mp_run_status     ;
    mp->make_text       = opt->make_text       ? opt->make_text       : mp_make_text      ;
    /* */
    mp->find_file_id    = opt->find_file_id;
    mp->open_file_id    = opt->open_file_id;
    /* */
    mp->run_script_id   = opt->run_script_id;
    mp->run_internal_id = opt->run_internal_id;
    mp->run_logger_id   = opt->run_logger_id;
    mp->run_overload_id = opt->run_overload_id;
    mp->run_error_id    = opt->run_error_id;
    mp->run_warning_id  = opt->run_warning_id;
    mp->run_status_id   = opt->run_status_id;
    mp->make_text_id    = opt->make_text_id;
    /* */
    if (opt->banner && *(opt->banner)) {
        mp->banner = mp_strdup(opt->banner);
    } else {
        mp->banner = mp_strdup(mp_default_banner);
    }
    switch (opt->math_mode) {
        case mp_math_scaled_mode:
            mp->math = mp_initialize_scaled_math(mp);
            break;
     // case mp_math_double_mode:
     //     mp->math = mp_initialize_double_math(mp);
     //     break;
        case mp_math_binary_mode:
            mp->math = mp_initialize_binary_math(mp);
            break;
        case mp_math_decimal_mode:
            mp->math = mp_initialize_decimal_math(mp);
            break;
        case mp_math_posit_mode:
            mp->math = mp_initialize_posit_math(mp);
            break;
        case mp_math_interval_mode:
            mp->math = mp_initialize_interval_math(mp);
            break;
        default:
            mp->math = NULL;
            break;
    }
    if (! mp->math) {
        mp->math = mp_initialize_double_math(mp);
        opt->math_mode = mp_math_double_mode;
    }
    mp->parameter_size = 4;
    mp->max_in_open = 0;
    mp->halt_on_error = opt->halt_on_error ? 1 : 0;
    mp->utf8_mode = opt->utf8_mode ? 1 : 0;
    mp->text_mode = opt->text_mode ? 1 : 0;
    mp->show_mode = opt->show_mode ? 1 : 0;
    mp->buf_size = 200;
    mp->buffer = mp_memory_allocate((size_t) (mp->buf_size + 1) * sizeof(unsigned char));
    mp_initialize_strings(mp);
    mp->interaction = opt->interaction;
    if (mp->interaction == mp_unspecified_mode || mp->interaction > mp_silent_mode) {
        mp->interaction = mp_error_stop_mode;
    }
    if (mp->interaction < mp_unspecified_mode) {
        mp->interaction = mp_batch_mode;
    }
    mp->finished = 0;
    mp->arithmic_error = 0;
    mp->less_digits = 0;
    mp->math_mode = opt->math_mode;
    mp->random_seed = opt->random_seed;

    for (int i = 0; i < 55; i++) {
        mp_new_fraction(mp->randoms[i]);
    }

    /*tex Symbols are not freed, so we only keep statistics. */

    mp->memory_pool[mp_token_pool]        = (mp_memory_pool_data) { .state = mp_pool_pooled,     .list = NULL, .pool = 0, .used = 0, .max = 0, .kept = 1000, .size = sizeof(mp_node_data) };
    mp->memory_pool[mp_symbol_pool]       = (mp_memory_pool_data) { .state = mp_pool_persistent, .list = NULL, .pool = 0, .used = 0, .max = 0, .kept =    0, .size = sizeof(mp_symbol_data) };
    mp->memory_pool[mp_pair_pool]         = (mp_memory_pool_data) { .state = mp_pool_pooled,     .list = NULL, .pool = 0, .used = 0, .max = 0, .kept = 1000, .size = sizeof(mp_pair_node_data) };
    mp->memory_pool[mp_color_pool]        = (mp_memory_pool_data) { .state = mp_pool_pooled,     .list = NULL, .pool = 0, .used = 0, .max = 0, .kept = 1000, .size = sizeof(mp_color_node_data) };
    mp->memory_pool[mp_transform_pool]    = (mp_memory_pool_data) { .state = mp_pool_pooled,     .list = NULL, .pool = 0, .used = 0, .max = 0, .kept =  250, .size = sizeof(mp_transform_node_data) };
    mp->memory_pool[mp_dash_pool]         = (mp_memory_pool_data) { .state = mp_pool_pooled,     .list = NULL, .pool = 0, .used = 0, .max = 0, .kept =  250, .size = sizeof(mp_dash_node_data) };
    mp->memory_pool[mp_knot_pool]         = (mp_memory_pool_data) { .state = mp_pool_pooled,     .list = NULL, .pool = 0, .used = 0, .max = 0, .kept = 1000, .size = sizeof(mp_knot_data) };
    mp->memory_pool[mp_shape_pool]        = (mp_memory_pool_data) { .state = mp_pool_pooled,     .list = NULL, .pool = 0, .used = 0, .max = 0, .kept = 1000, .size = sizeof(mp_shape_node_data) };
    mp->memory_pool[mp_start_pool]        = (mp_memory_pool_data) { .state = mp_pool_pooled,     .list = NULL, .pool = 0, .used = 0, .max = 0, .kept = 1000, .size = sizeof(mp_start_node_data) };
    mp->memory_pool[mp_stop_pool]         = (mp_memory_pool_data) { .state = mp_pool_pooled,     .list = NULL, .pool = 0, .used = 0, .max = 0, .kept = 1000, .size = sizeof(mp_stop_node_data) };
    mp->memory_pool[mp_value_pool]        = (mp_memory_pool_data) { .state = mp_pool_pooled,     .list = NULL, .pool = 0, .used = 0, .max = 0, .kept = 1000, .size = sizeof(mp_value_node_data) };
    mp->memory_pool[mp_symbolic_pool]     = (mp_memory_pool_data) { .state = mp_pool_pooled,     .list = NULL, .pool = 0, .used = 0, .max = 0, .kept = 1000, .size = sizeof(mp_node_data) };
    mp->memory_pool[mp_save_pool]         = (mp_memory_pool_data) { .state = mp_pool_pooled,     .list = NULL, .pool = 0, .used = 0, .max = 0, .kept =  250, .size = sizeof(mp_save_data) };
    mp->memory_pool[mp_if_pool]           = (mp_memory_pool_data) { .state = mp_pool_pooled,     .list = NULL, .pool = 0, .used = 0, .max = 0, .kept =  250, .size = sizeof(mp_if_data) };
    mp->memory_pool[mp_loop_pool]         = (mp_memory_pool_data) { .state = mp_pool_pooled,     .list = NULL, .pool = 0, .used = 0, .max = 0, .kept =  250, .size = sizeof(mp_loop_data) };
    mp->memory_pool[mp_subst_pool]        = (mp_memory_pool_data) { .state = mp_pool_pooled,     .list = NULL, .pool = 0, .used = 0, .max = 0, .kept =  250, .size = sizeof(mp_subst_data) };
    mp->memory_pool[mp_edge_object_pool]  = (mp_memory_pool_data) { .state = mp_pool_pooled,     .list = NULL, .pool = 0, .used = 0, .max = 0, .kept =  250, .size = sizeof(mp_edge_object) };
    mp->memory_pool[mp_edge_header_pool]  = (mp_memory_pool_data) { .state = mp_pool_pooled,     .list = NULL, .pool = 0, .used = 0, .max = 0, .kept =  250, .size = sizeof(mp_edge_header_node_data) };
    mp->memory_pool[mp_dash_object_pool]  = (mp_memory_pool_data) { .state = mp_pool_pooled,     .list = NULL, .pool = 0, .used = 0, .max = 0, .kept =  250, .size = sizeof(mp_dash_object) };
    mp->memory_pool[mp_knot_object_pool]  = (mp_memory_pool_data) { .state = mp_pool_pooled,     .list = NULL, .pool = 0, .used = 0, .max = 0, .kept = 1000, .size = sizeof(mp_knot_object) };
    mp->memory_pool[mp_shape_object_pool] = (mp_memory_pool_data) { .state = mp_pool_pooled,     .list = NULL, .pool = 0, .used = 0, .max = 0, .kept = 1000, .size = sizeof(mp_shape_object) };
    mp->memory_pool[mp_start_object_pool] = (mp_memory_pool_data) { .state = mp_pool_pooled,     .list = NULL, .pool = 0, .used = 0, .max = 0, .kept =  250, .size = sizeof(mp_start_object) };
    mp->memory_pool[mp_stop_object_pool]  = (mp_memory_pool_data) { .state = mp_pool_pooled,     .list = NULL, .pool = 0, .used = 0, .max = 0, .kept =  250, .size = sizeof(mp_stop_object) };
    mp->memory_pool[mp_identifiers_pool]  = (mp_memory_pool_data) { .state = mp_pool_counted,    .list = NULL, .pool = 0, .used = 0, .max = 0, .kept =    0, .count = 0 };
    mp->memory_pool[mp_bytemaps_pool]     = (mp_memory_pool_data) { .state = mp_pool_persistent, .list = NULL, .pool = 0, .used = 0, .max = 0, .step =   25, .size = sizeof(bytemap_data) };
    mp->memory_pool[mp_bytemap_data_pool] = (mp_memory_pool_data) { .state = mp_pool_counted,    .list = NULL, .pool = 0, .used = 0, .max = 0, .step =    0, .count = 0 };
    mp->memory_pool[mp_internals_pool]    = (mp_memory_pool_data) { .state = mp_pool_counted,    .list = NULL, .pool = 0, .used = 0, .max = 0, .step = 1000, .count = 0 };

    {
        int max = mp->memory_pool[mp_internals_pool].step + max_given_internal;
        size_t size = (size_t) (max + 1) * sizeof(mp_internal);
        mp->memory_pool[mp_internals_pool].max = max;
        mp->internal = mp_memory_allocate(size);
        memset(mp->internal, 0, size);
        for (int i = 1; i <= max; i++) {
            mp_new_number(mp->internal[i].v.data.n);
        }
        for (int i = 1; i <= max_given_internal; i++) {
            set_internal_type(i, mp_known_type);
        }
        set_internal_type(mp_number_system_internal, mp_string_type);
        set_internal_type(mp_job_name_internal, mp_string_type);
        set_internal_type(mp_less_digits_internal, mp_boolean_type);
        set_internal_type(mp_single_quote_mode_internal, mp_boolean_type);
    }

    mp_bytemap_ensure(mp, 0); /* forces an initial lot */

    mp->symbols = avl_create(mp_compare_symbols_entry, mp_copy_symbols_entry, mp_delete_symbols_entry, mp_memory_allocate, mp_memory_free, NULL);
    mp->frozen_symbols = avl_create(mp_compare_symbols_entry, mp_copy_symbols_entry, mp_delete_symbols_entry, mp_memory_allocate, mp_memory_free, NULL);
    mp->bisect_stack = mp_memory_allocate((size_t) (bisect_stack_size + 1) * sizeof(mp_number));
    if (mp->bisect_stack) {
        for (int i = 0; i < bisect_stack_size + 1; i++) {
            mp_new_number(mp->bisect_stack[i]);
        }
    }
    mp->stack_size = 16;
    mp->input_stack = mp_memory_allocate((size_t) (mp->stack_size + 1) * sizeof(mp_in_state_record));
    mp_reallocate_input_stack(mp, mp_file_bottom_text + 4);
    mp->parameter_stack = mp_memory_allocate((size_t) (mp->parameter_size + 1) * sizeof(mp_node));
    mp->max_read_files = 8;
    mp->read_filehandles = mp_memory_allocate((size_t) (mp->max_read_files + 1) * sizeof(void *));
    mp->read_filenames = mp_memory_allocate((size_t) (mp->max_read_files + 1) * sizeof(char *));
    mp->max_write_files = 8;
    mp->write_filehandles = mp_memory_allocate((size_t) (mp->max_write_files + 1) * sizeof(void *));
    mp->write_filenames = mp_memory_allocate((size_t) (mp->max_write_files + 1) * sizeof(char *));
    memset(mp->read_filenames, 0, sizeof(char *) * (mp->max_read_files  + 1));
    memset(mp->write_filenames, 0, sizeof(char *) * (mp->max_write_files + 1));
    mp_reallocate_paths(mp, 1000);
    /* in case we quit during initialization: */
    mp->history = mp_fatal_error_stop;
    mp_do_initialize(mp);
    mp_initialize_tables(mp);
 // switch (opt->math_mode) {
    switch (mp->math_mode) {
        case mp_math_scaled_mode:
            set_internal_string(mp_number_system_internal, mp_intern(mp, "scaled"));
            break;
     // case mp_math_double_mode:
     //     set_internal_string(mp_number_system_internal, mp_intern(mp, "double"));
     //     break;
        case mp_math_binary_mode:
            set_internal_string(mp_number_system_internal, mp_intern(mp, "binary"));
            break;
        case mp_math_decimal_mode:
            set_internal_string(mp_number_system_internal, mp_intern(mp, "decimal"));
            break;
        case mp_math_posit_mode:
            set_internal_string(mp_number_system_internal, mp_intern(mp, "posit"));
            break;
        case mp_math_interval_mode:
            set_internal_string(mp_number_system_internal, mp_intern(mp, "interval"));
            break;
        default:
            set_internal_string(mp_number_system_internal, mp_intern(mp, "double"));
            break;
    }
    mp_initialize_primitives(mp);
    mp_fix_date_and_time(mp);
    mp->history = mp_spotless;
    mp_set_precision();
    /*tex  fix up |job_name| */
    if (mp->job_name != NULL) {
        if (internal_string(mp_job_name_internal) != 0) {
            mp_delete_string_reference(mp, internal_string(mp_job_name_internal));
        }
        set_internal_string(mp_job_name_internal, mp_return_string(mp, mp->job_name));
    }
    return mp;
}

