/*
    See license.txt in the root of this project.
*/

# include "auxfile.h"
# include "auxmemory.h"
# include <stdio.h>
# include <sys/stat.h>
# include <stdbool.h>

# ifndef PATH_MAX
#     ifdef MAX_PATH
#         define PATH_MAX MAX_PATH
#     else
#         define PATH_MAX 260
#     endif
# endif

# ifdef _WIN32

    # include <windows.h>
    # include <ctype.h>
    # include <io.h>
    # include <shellapi.h>
    # include <fileapi.h>
    # include <winioctl.h>

    /*tex mingw-w64 lacks these winioctl.h bits that MSVC has, so define them ourselves. */

    # ifndef IO_REPARSE_TAG_MOUNT_POINT
    #  define IO_REPARSE_TAG_MOUNT_POINT 0xA0000003UL
    # endif
    # ifndef IO_REPARSE_TAG_SYMLINK
    #  define IO_REPARSE_TAG_SYMLINK     0xA000000CUL
    # endif
    # ifndef MAXIMUM_REPARSE_DATA_BUFFER_SIZE
    #  define MAXIMUM_REPARSE_DATA_BUFFER_SIZE 16384
    # endif

    /*tex Common header of REPARSE_DATA_BUFFER's symlink and mount-point variants. */

    typedef struct aux_reparse_data_buffer {
        DWORD ReparseTag;
        WORD  ReparseDataLength;
        WORD  Reserved;
        WORD  SubstituteNameOffset;
        WORD  SubstituteNameLength;
        WORD  PrintNameOffset;
        WORD  PrintNameLength;
        WCHAR PathBuffer[1];
    } aux_reparse_data_buffer;

    static void aux_utf8_finalize_path_slashes(char *path)
    {
        if (! path) {
            return;
        }
        bool is_unc = (path[0] == '\\' || path[0] == '/') && (path[1] == '\\' || path[1] == '/');
        if (is_unc) {
            for (char *p = path; *p != '\0'; p++) {
                if (*p == '/') *p = '\\';
            }
        } else {
            for (char *p = path; *p != '\0'; p++) {
                if (*p == '\\') *p = '/';
            }
        }
    }

    LPWSTR aux_utf8_to_wide(const char *utf8str)
    {
        if (utf8str) {
            int    length = MultiByteToWideChar(CP_UTF8, 0, utf8str, -1, NULL, 0); /* preroll */
            LPWSTR wide   = (LPWSTR) lmt_memory_malloc(sizeof(WCHAR) * length);
            MultiByteToWideChar(CP_UTF8, 0, utf8str, -1, wide, length);
            return wide;
        } else {
            return NULL;
        }
    }

    char *aux_utf8_from_wide(LPWSTR widestr)
    {
        if (widestr) {
            int   length  = WideCharToMultiByte(CP_UTF8, 0, widestr, -1, NULL, 0, NULL, NULL);
            char *utf8str = (char *) lmt_memory_malloc(sizeof(char) * length);
            WideCharToMultiByte(CP_UTF8, 0, widestr, -1, utf8str, length, NULL, NULL);
            return (char *) utf8str;
        } else {
            return NULL;
        }
    }

    FILE *aux_utf8_fopen(const char *path, const char *mode)
    {
        if (path && mode) {
            LPWSTR  wpath = aux_utf8_to_wide(path);
            LPWSTR  wmode = aux_utf8_to_wide(mode);
            FILE   *f     = _wfopen(wpath,wmode);
            lmt_memory_free(wpath);
            lmt_memory_free(wmode);
            return f;
        } else {
            return NULL;
        }
    }

    FILE *aux_utf8_popen(const char *path, const char *mode)
    {
        if (path && mode) {
            LPWSTR  wpath = aux_utf8_to_wide(path);
            LPWSTR  wmode = aux_utf8_to_wide(mode);
            FILE   *f     = _wpopen(wpath,wmode);
            lmt_memory_free(wpath);
            lmt_memory_free(wmode);
            return f;
        } else {
            return NULL;
        }
    }

    int aux_utf8_system(const char *cmd)
    {
        LPWSTR wcmd   = aux_utf8_to_wide(cmd);
        int    result = _wsystem(wcmd);
        lmt_memory_free(wcmd);
        return result;
    }

    int aux_utf8_remove(const char *name)
    {
        LPWSTR wname  = aux_utf8_to_wide(name);
        int    result = _wremove(wname);
        lmt_memory_free(wname);
        return result == 0;
    }

    int aux_utf8_rename(const char *oldname, const char *newname)
    {
        LPWSTR woldname = aux_utf8_to_wide(oldname);
        LPWSTR wnewname = aux_utf8_to_wide(newname);
        int    result   = _wrename(woldname, wnewname);
        lmt_memory_free(woldname);
        lmt_memory_free(wnewname);
        return result == 0;
    }

    int aux_utf8_setargv(char * **av, char **argv, int argc)
    {
        *av = NULL;
        if (argv) {
            int c = 0;
            LPWSTR *l = CommandLineToArgvW(GetCommandLineW(), &c);
            if (l != NULL) {
                char **v = lmt_memory_malloc(sizeof(char *) * c);
                if (v != NULL) {
                    for (int i = 0; i < c; i++) {
                        v[i] = aux_utf8_from_wide(l[i]);
                    }
                    *av = v;
                    /*tex Let's be nice with path names: |c:\\foo\\etc| */
                    if (c > 1) {
                        if ((strlen(v[c-1]) > 2) && isalpha(v[c-1][0]) && (v[c-1][1] == ':') && (v[c-1][2] == '\\')) {
                            for (char *p = v[c-1]+2; *p; p++) {
                                if (*p == '\\') {
                                    *p = '/';
                                }
                            }
                        }
                    }
                }
                LocalFree(l);
            }
            return c;
        } else {
            return argc;
        }
    }

    char *aux_utf8_getownpath(const char *file)
    {
        /* with a directory separator in the argument we can expand it directly ... */
        if (file && strpbrk(file, "/\\")) {
            return aux_utf8_expandpath(file);
        }
        /* ... otherwise the module path is the reliable answer for the own executable */
        if (file) {
            wchar_t wbuffer[MAX_PATH];
            DWORD wlen = GetModuleFileNameW(NULL, wbuffer, MAX_PATH);
            if (wlen > 0) {
                char *path = aux_utf8_from_wide(wbuffer);
                if (path && *path) {
                    for (size_t i = 0; path[i] != '\0'; i++) {
                        if (path[i] == '\\') {
                            path[i] = '/';
                        }
                    }
                    return path;
                }
            }
        }
        return lmt_memory_strdup(".");
    }
    /*tex
        We always return a copy so that we're consistent with windows/unix. On Windows a
        symbolic link or junction is a reparse point: open it without following and read
        the substitute name; anything else falls back to the path itself.
    */
    char *aux_utf8_readlink(const char *file)
    {
        char *link = NULL;
        LPWSTR wide = aux_utf8_to_wide(file);
        HANDLE handle = CreateFileW(
            wide,
            GENERIC_READ,
            FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
            NULL,
            OPEN_EXISTING,
            FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT,
            NULL
        );
        if (handle != INVALID_HANDLE_VALUE) {
            BYTE buffer[MAXIMUM_REPARSE_DATA_BUFFER_SIZE];
            DWORD size = 0;
            if (DeviceIoControl(handle, FSCTL_GET_REPARSE_POINT, NULL, 0, buffer, sizeof(buffer), &size, NULL)
                && size >= offsetof(aux_reparse_data_buffer, PathBuffer)
            ) {
                aux_reparse_data_buffer *rb = (aux_reparse_data_buffer *) buffer;
                if (rb->ReparseTag == IO_REPARSE_TAG_SYMLINK || rb->ReparseTag == IO_REPARSE_TAG_MOUNT_POINT) {
                    LPWSTR sub  = rb->PathBuffer;
                    int    off  = rb->SubstituteNameOffset / (int) sizeof(WCHAR);
                    int    len  = rb->SubstituteNameLength / (int) sizeof(WCHAR);
                    LPWSTR name = (LPWSTR) lmt_memory_malloc((len + 1) * sizeof(WCHAR));
                    if (name) {
                        memcpy(name, sub + off, len * sizeof(WCHAR));
                        name[len] = L'\0';
                        /* strip the non-local prefix: \??\ or \??\UNC\ */
                        if (wcsncmp(name, L"\\??\\UNC\\", 8) == 0) {
                            memmove(name + 1, name + 7, (len - 6) * sizeof(WCHAR));
                            name[0] = L'\\';
                            name[len - 6] = L'\0';
                        } else if (wcsncmp(name, L"\\??\\", 4) == 0) {
                            memmove(name, name + 4, (len - 4) * sizeof(WCHAR) + sizeof(WCHAR));
                        }
                        link = aux_utf8_from_wide(name);
                        lmt_memory_free(name);
                    }
                }
            }
            CloseHandle(handle);
        }
        lmt_memory_free(wide);
        return link ? link : lmt_memory_strdup(file);
    }

    /* Derived from a Gemini query: */

    char *aux_utf8_expandpath(const char *file)
    {
        if (! file) {
            return NULL;
        }
        LPWSTR wide = aux_utf8_to_wide(file);
        if (! wide) {
            return NULL;
        }
        char *result = NULL;
        DWORD required_size = GetFullPathNameW(wide, 0, NULL, NULL);
        if (required_size > 0) {
            LPWSTR path = (LPWSTR) lmt_memory_malloc((required_size + 1) * sizeof(WCHAR));
            DWORD  size = GetFullPathNameW(wide, required_size, path, NULL);
            if (size > 0 && size < required_size) {
                path[size] = L'\0';
                result = aux_utf8_from_wide(path);
            }
            lmt_memory_free(path);
        }
        lmt_memory_free(wide);
        if (! result) {
            result = lmt_memory_strdup(file);
        }
        aux_utf8_finalize_path_slashes(result);
        return result;
    }

    /* Derived from a Gemini query: */

    char *aux_utf8_canonicalize(const char *file)
    {
        if (! file) {
            return NULL;
        }
        LPWSTR wide = aux_utf8_to_wide(file);
        if (! wide) {
            return NULL;
        }
        HANDLE handle = CreateFileW(
            wide,
            GENERIC_READ,
            FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
            NULL,
            OPEN_EXISTING,
            FILE_FLAG_BACKUP_SEMANTICS,
            NULL
        );
        char *result = NULL;
        if (handle != INVALID_HANDLE_VALUE) {
            DWORD required_size = GetFinalPathNameByHandleW(handle, NULL, 0, VOLUME_NAME_DOS);
            if (required_size > 0) {
                LPWSTR path = (LPWSTR) lmt_memory_malloc((required_size + 1) * sizeof(WCHAR));
                DWORD  size = GetFinalPathNameByHandleW(handle, path, required_size, VOLUME_NAME_DOS);
                if (size > 0 && size < required_size) {
                    path[size] = L'\0';
                    LPWSTR clean_path = path;
                    if (wcsncmp(clean_path, L"\\\\?\\", 4) == 0) {
                        clean_path += 4;
                        if (wcsncmp(clean_path, L"UNC\\", 4) == 0) {
                            clean_path += 2;
                            clean_path[0] = L'\\';
                        }
                    }
                    result = aux_utf8_from_wide(clean_path);
                }
                lmt_memory_free(path);
            }
            CloseHandle(handle);
        }
        lmt_memory_free(wide);
        if (! result) {
            result = aux_utf8_expandpath(file);
        } else {
            aux_utf8_finalize_path_slashes(result);
        }
        return result;
    }

# else

    # include <string.h>
    # include <stdlib.h>
    # include <unistd.h>
    # include <limits.h>

    int aux_utf8_remove(const char *name)
    {
        return remove(name) == 0;
    }

    int aux_utf8_rename(const char *oldname, const char *newname)
    {
        return rename(oldname, newname) == 0;
    }

    int aux_utf8_setargv(char * **av, char **argv, int argc)
    {
        *av = argv;
        return argc;
    }

    char *aux_utf8_getownpath(const char *file)
    {
        if (! file) {
            return lmt_memory_strdup(".");
        }
        if (strchr(file, '/')) {
            /* with a directory separator in the argument we can expand it directly ... */
            return aux_utf8_expandpath(file);
        } else {
            const char *pathenv    = getenv("PATH");
            char       *searchpath = pathenv ? lmt_memory_strdup(pathenv) : NULL;
            const char *index      = searchpath;
            char       *path       = NULL;
            if (index) {
                const char *esp;
                size_t totallen  = 0;
                size_t filelen   = strlen(file);
                size_t prefixlen = 0;
                do {
                    esp = strchr(index, ':');
                    if (esp) {
                        prefixlen = (size_t) (esp - index);
                    } else {
                        prefixlen = strlen(index);
                    }
                    if (prefixlen == 0 || index[prefixlen - 1] == '/') {
                        totallen = prefixlen + filelen;
# ifdef PATH_MAX
                        if (totallen >= PATH_MAX) {
                            if (esp) {
                                index = esp + 1;
                            }
                            continue;
                        }
# endif
                        path = lmt_memory_malloc(totallen + 1);
                        if (path) {
                            memcpy(path, index, prefixlen);
                            memcpy(path + prefixlen, file, filelen);
                        } else {
                            goto OEPS;
                        }
                    } else {
                        totallen = prefixlen + filelen + 1;
# ifdef PATH_MAX
                        if (totallen >= PATH_MAX) {
                            if (esp) {
                                index = esp + 1;
                            }
                            continue;
                        }
# endif
                        path = lmt_memory_malloc(totallen + 1);
                        if (path) {
                            memcpy(path, index, prefixlen);
                            path[prefixlen] = '/';
                            memcpy(path + prefixlen + 1, file, filelen);
                        } else {
                            goto OEPS;
                        }
                    }
                    path[totallen] = '\0';
                    if (access(path, X_OK) >= 0) {
                        break;
                    }
                    lmt_memory_free(path);
                    path = NULL;
                    if (esp) {
                        index = esp + 1;
                    }
                } while (esp);
            }
          OEPS:
            lmt_memory_free(searchpath);
            if (path) {
                return path;
            } else {
                return lmt_memory_strdup(".");
            }
        }
    }

    /*tex We always return a copy so that we're consistent with windows/unix. */

    char *aux_utf8_readlink(const char *file)
    {
        int size = 256;
        while (1) {
            char *target = lmt_memory_malloc(size);
            if (! target) {
                break;
            } else {
                ssize_t tsize = readlink(file, target, size);
                if (tsize <= 0) {
                    lmt_memory_free(target);
                    break;
                } else if (tsize < size) {
                    target[tsize] = '\0';
                    return target;
                } else {
                    size *= 2;
                }
            }
        }
        return lmt_memory_strdup(file);
    }

    /* Derived from a Gemini query: */

    static void aux_utf8_normalize_posix_path(char *path)
    {
        if (! path || path[0] == '\0') {
            return;
        }
        char *src = path;
        char *dst = path;
        bool last_was_slash = false;
        while (*src != '\0') {
            if (*src == '/') {
                if (!last_was_slash) {
                    *dst++ = '/';
                    last_was_slash = true;
                }
            } else {
                *dst++ = *src;
                last_was_slash = false;
            }
            src++;
        }
        *dst = '\0';
        bool  is_absolute = (path[0] == '/');
        char *token       = is_absolute ? path + 1 : path;
        /* upper bound for the segment stack: one more than the number of slashes */
        int seg_max = 1;
        for (char *p = token; *p != '\0'; p++) {
            if (*p == '/') {
                seg_max++;
            }
        }
        char **segments = (char **) lmt_memory_malloc(seg_max * sizeof(char *));
        if (! segments) {
            return; /* keep the slash-collapsed path */
        }
        int seg_count = 0;
        while (*token != '\0') {
            char *slash = strchr(token, '/');
            if (slash) {
                *slash = '\0';
            }
            if (strcmp(token, ".") == 0 || strcmp(token, "") == 0) {
                /* Skip */
            } else if (strcmp(token, "..") == 0) {
                if (seg_count > 0) {
                    seg_count--;
                }
            } else {
                segments[seg_count++] = token;
            }
            if (! slash) {
                break;
            }
            token = slash + 1;
        }
        dst = path;
        if (is_absolute) {
            *dst++ = '/';
        }
        for (int i = 0; i < seg_count; i++) {
            if (i > 0) {
                if (dst > path && dst[-1] != '/') {
                    *dst++ = '/';
                }
            }
            size_t len = strlen(segments[i]);
            memmove(dst, segments[i], len); /* segments point into the same buffer */
            dst += len;
        }
        lmt_memory_free(segments);
        if (dst == path) {
            *dst++ = is_absolute ? '/' : '.';
        }
        *dst = '\0';
    }

    /* Derived from a Gemini query: */

    char *aux_utf8_expandpath(const char *file)
    {
        if (! file) {
            return NULL;
        }
        char *result = NULL;
        if (file[0] == '/') {
            result = lmt_memory_strdup(file);
        } else {
            char cwd[PATH_MAX];
            if (getcwd(cwd, sizeof(cwd)) != NULL) {
                size_t len = strlen(cwd) + 1 + strlen(file) + 1;
                result = (char *) lmt_memory_malloc(len);
                if (result) {
                    snprintf(result, len, "%s/%s", cwd, file);
                }
            }
        }
        if (! result) {
            result = lmt_memory_strdup(file);
        }
        aux_utf8_normalize_posix_path(result);
        return result;
    }

    /* Derived from a Gemini query: */

    char *aux_utf8_canonicalize(const char *file)
    {
        if (! file) {
            return NULL;
        } else {
            char resolved[PATH_MAX];
            if (realpath(file, resolved) != NULL) {
                return lmt_memory_strdup(resolved);
            } else {
                return aux_utf8_expandpath(file);
            }
        }
    }

# endif

# ifndef S_ISREG
    # define S_ISREG(mode) (mode & _S_IFREG)
# endif

# ifdef _WIN32

    char *aux_basename(const char *name) {
        char base[PATH_MAX + 1];
        char suff[PATH_MAX + 1];
        _splitpath(name,NULL,NULL,base,suff);
        {
            size_t b = strlen((const char*)base);
            size_t s = strlen((const char*)suff);
            char *result = (char *) lmt_memory_malloc(sizeof(char) * (b+s+1));
            if (result) {
                memcpy(&result[0], &base[0], b);
                memcpy(&result[b], &suff[0], s);
                result[b + s] = '\0';
            }
            return result;
        }
    }

    char *aux_dirname(const char *name) {
        char driv[PATH_MAX + 1];
        char path[PATH_MAX + 1];
        _splitpath(name,driv,path,NULL,NULL);
        {
            size_t d = strlen((const char*)driv);
            size_t p = strlen((const char*)path);
            char *result = (char *) lmt_memory_malloc(sizeof(char) * (d+p+1));
            if (result) {
                if (p > 0 && (path[p - 1] == '/' || path[p - 1] == '\\')) {
                    --p;
                }
                memcpy(&result[0], &driv[0], d);
                memcpy(&result[d], &path[0], p);
                result[d + p] = '\0';
            }
            return result;
        }
    }

    int aux_is_readable(const char *filename)
    {
        struct  _stati64 info;
        LPWSTR  w = aux_utf8_to_wide(filename);
        int     r = _wstati64(w, &info);
        int     a = _waccess(w, R_OK);
        lmt_memory_free(w);
        return (r == 0)
            && (S_ISREG(info.st_mode))
            && (a == 0);
    }

# else

    # include <libgen.h>

    int aux_is_readable(const char *filename)
    {
        struct stat finfo;
        return (stat(filename, &finfo) == 0)
            && S_ISREG(finfo.st_mode)
            && (access(filename, R_OK) == 0);
    }

# endif
