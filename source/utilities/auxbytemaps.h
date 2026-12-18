/*
    See license.txt in the root of this project.
*/

/*tex
    This code started out as being part of MP but it make sense to isolate it. We have 
    several components that need to access bytemaps so we can share some. 
*/ 

# ifndef LMT_UTILITIES_BYTEMAPS_H
# define LMT_UTILITIES_BYTEMAPS_H

# include <ctype.h>
# include <stddef.h>

# define bytemap_min 0x0001
# define bytemap_max 0x2000 /* 8K : already becomes pretty slow */

typedef enum bytemap_options {
    bytemap_option_persistent = 1,
    bytemap_option_posit      = 2,
} bytemap_options;

typedef enum bytemap_reductions {
    bytemap_reduction_weighted = 0,
    bytemap_reduction_average  = 1,
    bytemap_reduction_minmax   = 2,
} bytemap_reductions;

typedef enum bytemap_models {
    bytemap_gray = 0,
    bytemap_rgb  = 1,
    bytemap_rgba = 2,
    bytemap_cmyk = 3,
} bytemap_models;

typedef enum bytemap_usage {
    bytemap_usage_unset = 0,
    bytemap_usage_glyph = 1,
} bytemap_usage;

typedef struct bytemap_slot {
    union {
        unsigned      value;
        unsigned char slot[4];
        struct {
            unsigned char r;
            unsigned char g;
            unsigned char b;
            unsigned char a;
        };
        struct {
            unsigned char c;
            unsigned char m;
            unsigned char y;
            unsigned char k;
        };
    };
} bytemap_slot;

typedef struct bytemap_data {
    union {
        unsigned char *data; /* nz = 1|3 */ /* nz = 1|3 */
        unsigned char *gray;                /* nz = 1   */
        bytemap_slot  *rgba;                /* nz = 4   */
        bytemap_slot  *cmyk;                /* nz = 4   */
    };
    int    nx;
    int    ny;
    int    nz;
    int    ox;
    int    oy;
    int    options;
    int    model;
    /* */
    int    usage;
    double scale;   // glyph-units-to-pixel scale used during rendering
    double advance; // unshifted glyph width in font units (so kerning/positioning math knows the original advance alongside ox/oy)
} bytemap_data;

# define bm_current_y(ny,y)  (ny-y-1)
# define bm_first_y(ny,y,dy) (bm_current_y(ny,y)-dy+1)
# define bm_last_y(ny,y,dy)  (bm_current_y(ny,y)-1)

static inline unsigned char valid_byte(int value)
{
    if (value < 0) {
        return 0;
    } else if (value > 255) {
        return 255;
    } else {
        return (unsigned char) value;
    }
}

static inline int bytemap_okay(int nx, int ny, int nz)
{
    return 
        nx >= 1 && nx <= bytemap_max &&
        ny >= 1 && ny <= bytemap_max &&
       (nz == 1 || nz == 3);
}

extern void   bytemap_wipe           (bytemap_data *bytemap);
extern void   bytemap_allocate       (bytemap_data *bytemap, int nx, int ny, int nz, size_t *count);
extern int    bytemap_reset          (bytemap_data *bytemap, size_t *count);
extern void   bytemap_reduce         (bytemap_data *bytemap, int method, size_t *count);
extern void   bytemap_slice_gray     (bytemap_data *bytemap, int x, int y, int dx, int dy, int s);
extern void   bytemap_slice_rgb      (bytemap_data *bytemap, int x, int y, int dx, int dy, int r, int g, int b);
extern void   bytemap_slice_range    (bytemap_data *bytemap, int x, int y, int dx, int dy, int min, int max);
extern int    bytemap_bounds         (bytemap_data *bytemap, int value, int *lx, int *ly, int *rx, int *ry, int compensate);
extern void   bytemap_clip           (bytemap_data *bytemap, int value, size_t *count);
extern void   bytemap_copy           (bytemap_data *source, bytemap_data *target, size_t *count);
              
extern int    bytemap_has_byte_gray  (bytemap_data *bytemap, int s);
extern int    bytemap_has_byte_range (bytemap_data *bytemap, int min, int max);
extern int    bytemap_has_byte_rgb   (bytemap_data *bytemap, int r, int g, int b);

/*tex We assume that bytemap has a value and we hope for inlining. */

extern void   bytemap_set_gray       (bytemap_data *bytemap, int x, int y, int s);
extern void   bytemap_set_rgb        (bytemap_data *bytemap, int x, int y, int r, int g, int b);
extern void   bytemap_set_gray_add   (bytemap_data *bytemap, int x, int y, int s1, int s2, int s3);
extern void   bytemap_set_gray_min   (bytemap_data *bytemap, int x, int y, int s1, int s2, int s3);

extern void   bytemap_fill_gray      (bytemap_data *bytemap, int s);
extern void   bytemap_fill_rgb       (bytemap_data *bytemap, int r, int g, int b);
extern void   bytemap_invert         (bytemap_data *source, bytemap_data *target);

/*tex beware: returns an allocated copy*/

extern int    bytemap_get_byte       (bytemap_data *bytemap, int x, int y, int z);
extern void   bytemap_get_bytes      (bytemap_data *bytemap, int x, int y, unsigned char *b1, unsigned char *b2, unsigned char *b3);
extern char * bytemap_get_value      (bytemap_data *bytemap, int *nx, int *ny, int *nz);
extern double bytemap_get_luminance  (bytemap_data *bytemap, int x, int y);

extern void   bytemap_downsample     (bytemap_data *source, bytemap_data *target, int r);
extern void   bytemap_downgrade      (bytemap_data *source, bytemap_data *target, int r);
extern void   bytemap_filter         (bytemap_data *source, bytemap_data *target, int wx, int wy, double *map);
extern void   bytemap_overlay        (bytemap_data *source, bytemap_data *target, int sx, int sy, int tx, int ty, int nx, int ny);

# endif
