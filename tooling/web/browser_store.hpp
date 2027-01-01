#pragma once
#include <emscripten.h>

// Profiles only contain short UTF-8 records. The browser's synchronous
// key/value store commits each checkpoint before navigation can discard it.
inline void browserRestore(const char *name) {
    EM_ASM({
        const file = UTF8ToString($0);
        try {
            const value = localStorage.getItem('slipstream.v1:' + file);
            if (value !== null) FS.writeFile(file, value);
        } catch (e) {
            // Embedded frames can disable storage. MEMFS still supports a run.
        }
    }, name);
}

inline bool browserStore(const char *name, const char *data, size_t size) {
    return EM_ASM_INT({
        const file = UTF8ToString($0);
        const text = UTF8ToString($1, $2);
        try {
            FS.writeFile(file, text);
        } catch (e) {
            return 0;
        }
        try {
            localStorage.setItem('slipstream.v1:' + file, text);
        } catch (e) {
            if (file.endsWith('/school-v1.txt')) return 0;
            if (file.indexOf('/distance-') >= 0 || file.endsWith('/ghost-race.slip')) return 0;
            if (!Module['storageWarning']) {
                Module['storageWarning'] = true;
                console.warn('Browser storage unavailable. Progress lasts until the page closes.');
            }
        }
        return 1;
    }, name, data, size);
}
