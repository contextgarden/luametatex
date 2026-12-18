/*
    See license.txt in the root of this project.
*/

# ifndef LMT_MPPRINT_H
# define LMT_MPPRINT_H

extern void         mp_check_arithmic          (MP mp);
extern void         mp_check_overload          (MP mp, mp_symbol p);
extern void         mp_close_file              (MP mp, void *f);
extern void         mp_confusion               (MP mp, const char *s);
extern void         mp_do_initialize           (MP mp);
extern void         mp_error                   (MP mp, const char *msg, const char *hlp);
extern void         mp_formatted_error         (MP mp, const char *hlp, const char *fmt, ...);
extern void         mp_formatted_back_error    (MP mp, const char *hlp, const char *fmt, ...);
extern void         mp_formatted_warn          (MP mp, const char *fmt, ...);
extern void         mp_formatted_fatal_error   (MP mp, const char *fmt, ...);
extern int          mp_error_code              (MP mp, int n);
extern void         mp_fatal_error             (MP mp, const char *s);
extern char      *  mp_find_file               (MP mp, const char *fname, const char *fmode, int ftype);
extern void         mp_flush_node_list         (MP mp, mp_node p);
extern void         mp_free_instance           (MP mp);
extern void         mp_free_symbolic_node      (MP mp, mp_node p);
extern int          mp_input_ln                (MP mp, void *f);
extern void         mp_jump_out                (MP mp);
extern void       * mp_memory_allocate         (size_t size);
extern void       * mp_memory_clear_allocate   (size_t size);
extern void       * mp_memory_clear_reallocate (void *p, size_t oldsize, size_t newsize);
extern void         mp_memory_free             (void *p);
extern void       * mp_memory_reallocate       (void *p, size_t size);
extern void         mp_new_randoms             (MP mp);
extern mp_node      mp_new_symbolic_node       (MP mp);
extern void         mp_normalize_selector      (MP mp);
extern void       * mp_open_file               (MP mp, const char *fname, const char *fmode, int ftype);
extern int          mp_open_in                 (MP mp, void **f, int ftype);
extern int          mp_open_out                (MP mp, void **f, int ftype);
extern const char * mp_operator_string         (int c);
extern void         mp_print_char              (MP mp, unsigned char chr);
extern void         mp_print_e_str             (MP mp, const char *str);
extern void         mp_print_flush_line        (MP mp);
extern void         mp_print_format            (MP mp, const char *format, ...);
extern void         mp_print_ln                (MP mp);
extern void         mp_print_nl                (MP mp, const char *str);
extern void         mp_print_operator          (MP mp, int c);
extern void         mp_print_string            (MP mp, const char *str);
extern char       * mp_read_file               (MP mp, void *f, size_t *size);
extern void         mp_reallocate_buffer       (MP mp, size_t l);
extern void         mp_run_internal            (MP mp, int action, int n, int type, const char *iname);
extern const char * mp_type_string             (int t);
extern void         mp_warn                    (MP mp, const char *msg);
extern void         mp_write_file              (MP mp, void *f, const char *s);

# endif
