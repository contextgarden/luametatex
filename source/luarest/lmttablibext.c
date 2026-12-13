/*
    See license.txt in the root of this project.
*/

/*
    There are a few table helpers spread over other modules but it makes more sense 
    to put a few here. 
*/

# include "luametatex.h"

/*tex

    Finding the median in an array can be done like this: 

    \starttyping
    local function median(t)
        local n = #t
        if n > 0 then
            sort(t)
            return n % 2 == 1 and t[(n+1)/2] or (t[n/2] + t[n/2+1]) / 2
        end
    end
    \stoptyping

    In |lmtstrlibext| there are a few places where get aroudn the fact that we don't have access 
    to the \LUA\ sort function, so I wondered if we could speed this up with a C helper. As I was
    playing with mistral, I decided to let it do some benchmarks and here is what it replied after 
    it had made a prototype. We expose am isulated  reference \CONTEXT\ tree that also has the 
    source code.

    \startnarrower 
    A median needs selection, not a full sort, so the main entry point uses Wirth-style quickselect 
    with a median-of-three pivot: O(n) average versus O(n log n) for table.sort / qsort.

    The functions take a table at index 1 and never mutate it. They use raw access (lua_rawlen 
    / lua_rawgeti), which skips __index/__len metamethods; that is fine for plain number arrays, 
    which is what the benchmark and the intended callers use.
    \stopnarrower

    Here are some statistics with, so we gain even more due to the way we compile): 

    \starttyping
    ## Results (best of batches, µs/call)

    | n      | lua sort (orig) | lua quickselect | C quickselect | C qsort |
    |-------:|----------------:|----------------:|--------------:|--------:|
    | 10     | 1.4             | 2.1             | 0.04          | 0.06    |
    | 100    | 15.3            | 10.7            | 1.1           | 2.8     |
    | 1 000  | 214             | 94              | 11            | 67      |
    | 10 000 | 2 736           | 873             | 198           | 945     |
    | 100 000| 34 543          | 8 389           | 1 918         | 11 541  |

    In the real engine (patched Lua 5.5, Lua-only comparison): quickselect is 1.5× faster at 
    n=1000, 2.7× at n=10 000; all variants return equal medians.
    \stoptyping

    In the meantime a few more helpers were added in the same spirit: |mean| and |minmax|
    stream over the table in one pass and need no temporary array, while |quantile|
    generalizes the median with linear interpolation between adjacent ranks.

    I did the usual cleanup before integrating this solution. I must admit that mistral is 
    quite okay (I played with the cli interface). After the median we added mean, minmax and
    quantile and it perfectly followed the way I had adapted the code. 

*/

inline static double *tablib_collect(lua_State *L, size_t *len)
{
    size_t  n = lua_rawlen(L, 1);
    double *a = (double *) lmt_memory_malloc((n ? n : 1) * sizeof(double));
    if (a == NULL) {
        luaL_error(L, "median: out of memory");
    }
    for (size_t i = 1; i <= n; i++) {
        lua_rawgeti(L, 1, (lua_Integer) i);
        int    isnum = 0;
        double v     = lua_tonumberx(L, -1, &isnum);
        lua_pop(L, 1);
        if (! isnum) {
            lmt_memory_free(a);
            luaL_error(L, "median: non-numeric value at index %d", (int) i);
        }
        a[i - 1] = v;
    }
    *len = n;
    return a;
}

inline static void tablib_dswap(double *a, double *b)
{
    double t = *a;
    *a       = *b;
    *b       =  t;
}

/* Wirth-style quickselect with median-of-three pivot, 0-based rank k. */

static double tablib_qselect(double *a, long n, long k)
{
    long lo = 0;
    long hi = n - 1;
    while (lo < hi) {
        long mid = lo + (hi - lo) / 2;
        if (a[mid] < a[lo]) { tablib_dswap(&a[mid], &a[lo] ); }
        if (a[hi]  < a[lo]) { tablib_dswap(&a[hi],  &a[lo] ); }
        if (a[hi]  < a[mid]){ tablib_dswap(&a[hi],  &a[mid]); }
        double pivot = a[mid];
        long   i     = lo; 
        long   j     = hi;
        while (i <= j) {
            while (a[i] < pivot) { i++; }
            while (a[j] > pivot) { j--; }
            if (i <= j) {
                tablib_dswap(&a[i], &a[j]);
                i++;
                j--;
            }
        }
        if (k <= j) {
            hi = j;
        } else if (k >= i) {
            lo = i;
        } else {
            break; /* k lands in the pivot-equal block */
        }
    }
    return a[k];
}

static int tablib_median(lua_State *L)
{
    size_t  n = 0;
    double *a = tablib_collect(L, &n);
    if (n == 0) {
        lmt_memory_free(a);
        return 0;
    }
    double m;
    if (n % 2 == 1) {
        m = tablib_qselect(a, (long) n, (long) ((n - 1) / 2));
    } else {
        m = (tablib_qselect(a, (long) n, (long) (n / 2 - 1))
           + tablib_qselect(a, (long) n, (long) (n / 2))) / 2;
    }
    lmt_memory_free(a);
    lua_pushnumber(L, m);
    return 1;
}

/*tex

    The p-quantile with linear interpolation between adjacent ranks (the same convention as numpy's
    default): median(t) equals quantile(t, 0.5) up to a possible difference in the last unit in the 
    last place due to rounding.

*/

static int tablib_quantile(lua_State *L)
{
    size_t  n = 0;
    double  p = luaL_checknumber(L, 2);
    if (! (p >= 0 && p <= 1)) {
        luaL_error(L, "quantile: fraction out of range (0 <= p <= 1)");
    }
    double *a = tablib_collect(L, &n);
    if (n == 0) {
        lmt_memory_free(a);
        return 0;
    }
    double  h    = (double) (n - 1) * p;
    size_t  lo   = (size_t) floor(h);
    double  frac = h - (double) lo;
    double  m;
    if (lo == n - 1) {
        m = a[lo];
    } else {
        m = tablib_qselect(a, (long) n, (long) lo);
        if (frac > 0) {
            double hi = tablib_qselect(a, (long) n, (long) lo + 1);
            m += frac * (hi - m);
        }
    }
    lmt_memory_free(a);
    lua_pushnumber(L, m);
    return 1;
}

/*tex

    Mean and minmax stream over the table in one pass, so they don't need the temporary array that
    median and quantile use.

*/

static int tablib_mean(lua_State *L)
{
    size_t n = lua_rawlen(L, 1);
    if (n == 0) {
        return 0;
    }
    double sum = 0;
    for (size_t i = 1; i <= n; i++) {
        lua_rawgeti(L, 1, (lua_Integer) i);
        int    isnum = 0;
        double v     = lua_tonumberx(L, -1, &isnum);
        lua_pop(L, 1);
        if (! isnum) {
            luaL_error(L, "mean: non-numeric value at index %d", (int) i);
        }
        sum += v;
    }
    lua_pushnumber(L, sum / (double) n);
    return 1;
}

static int tablib_minmax(lua_State *L)
{
    size_t n = lua_rawlen(L, 1);
    if (n == 0) {
        return 0;
    }
    double mn = 0;
    double mx = 0;
    for (size_t i = 1; i <= n; i++) {
        lua_rawgeti(L, 1, (lua_Integer) i);
        int    isnum = 0;
        double v     = lua_tonumberx(L, -1, &isnum);
        lua_pop(L, 1);
        if (! isnum) {
            luaL_error(L, "minmax: non-numeric value at index %d", (int) i);
        }
        if (i == 1 || v < mn) { mn = v; }
        if (i == 1 || v > mx) { mx = v; }
    }
    lua_pushnumber(L, mn);
    lua_pushnumber(L, mx);
    return 2;
}

static const luaL_Reg tablib_function_list[] = {
    { "mean",     tablib_mean     },
    { "median",   tablib_median   },
    { "minmax",   tablib_minmax   },
    { "quantile", tablib_quantile },
    { NULL,       NULL            },
};

int luaextend_table(lua_State * L)
{
    lua_getglobal(L, "table");
    for (const luaL_Reg *lib = tablib_function_list; lib->name; lib++) {
        lua_pushcfunction(L, lib->func);
        lua_setfield(L, -2, lib->name);
    }
    lua_pop(L, 1);
    return 1;
}