/*
    See license.txt in the root of this project.
*/

# include <ctype.h>

# include <utilmd5.h>
# include <utiliof.h>
# include <utilbasexx.h>

# include "luametatex.h"


# define MD5_RESULT_LENGTH (MD5_STRING_LENGTH-1)

# define md5_body(MD5_LENGTH, CONVERSION, RESULT_LENGTH) do { \
    if (lua_type(L, 1) == LUA_TSTRING) { \
        uint8_t result[MD5_LENGTH]; \
        size_t size = 0; \
        const char *data = lua_tolstring(L, 1, &size); \
        md5_digest(data, size, (unsigned char *) result, CONVERSION); \
        lua_pushlstring(L, (const char *) result, RESULT_LENGTH); \
        return 1; \
    } \
    return 0; \
} while (0)

static int md5lib_sum(lua_State *L) { md5_body(MD5_DIGEST_LENGTH, MD5_BYTES, MD5_DIGEST_LENGTH); }
static int md5lib_hex(lua_State *L) { md5_body(MD5_STRING_LENGTH, MD5_LCHEX, MD5_RESULT_LENGTH); }
static int md5lib_HEX(lua_State *L) { md5_body(MD5_STRING_LENGTH, MD5_UCHEX, MD5_RESULT_LENGTH); }

static struct luaL_Reg md5lib_function_list[] = {
    { "sum", md5lib_sum },
    { "hex", md5lib_hex },
    { "HEX", md5lib_HEX },
    { NULL,  NULL       },
};

int luaopen_md5(lua_State *L) {
    lua_newtable(L);
    luaL_setfuncs(L, md5lib_function_list, 0);
    return 1;
}
