#pragma once
#include <cerrno>
#include <emscripten.h>
#include <string_view>

inline bool browserCampaign(std::string_view file) {
    file.remove_prefix(file.rfind('/') + 1);
    if (file == "campaign-slot-v1.txt") return true;
    const auto ext = file.rfind('.');
    if (ext == file.npos) return false;
    auto stem = file.substr(0, ext);
    if (stem.ends_with("-2") || stem.ends_with("-3")) stem.remove_suffix(2);
    return file.substr(ext) == ".save" ? stem == "bko-v1" :
           file.substr(ext) == ".txt" && (stem == "beacon-v1" || stem == "times-30" || stem == "suit-v1");
}

// Only a successful read (including a confirmed missing key) allows a campaign
// to be opened or replaced. Never expose a previous tab snapshot after a failed
// refresh. Preferences outside the campaign keep their in-session fallback.
inline bool browserRestore(const char *name) {
    return EM_ASM_INT({
        const file = UTF8ToString($0);
        const discard = () => {
            try { FS.unlink(file); }
            catch (e) { return e.errno === $2; }
            return true;
        };
        try {
            const value = localStorage.getItem('slipstream.v1:' + file);
            if (value === null) return discard() ? 1 : 0;
            FS.writeFile(file, value);
            return 1;
        } catch (e) {
            if ($1) {
                discard();
                Module['storageWarning'] = true;
            }
            return 0;
        }
    }, name, browserCampaign(name), ENOENT);
}

// MEMFS mirrors the last record this tab actually read. Check that snapshot
// again immediately before changing storage, including for non-revisioned
// sidecars. localStorage has no atomic cross-tab compare-and-exchange.
inline bool browserCommit(const char *name, const char *data, size_t size, bool erase) {
    return EM_ASM_INT({
        const file = UTF8ToString($0);
        const key = 'slipstream.v1:' + file;
        let staged = $3 ? null : file + '.pending';
        try {
            const text = $3 ? null : UTF8ToString($1, $2);
            if (!$3) FS.writeFile(staged, text);
            let before = null;
            try { before = FS.readFile(file, {encoding:'utf8'}); }
            catch (e) { if (e.errno !== $4) return 0; }
            const current = localStorage.getItem(key);
            if ($3 && current === null) {
                if (before !== null) FS.unlink(file);
                return 1;
            }
            if (current !== before) return 0;
            if ($3) localStorage.removeItem(key);
            else localStorage.setItem(key, text);
            if (localStorage.getItem(key) !== text) return 0;
            if ($3) FS.unlink(file);
            else {
                FS.rename(staged, file);
                staged = null;
            }
            return 1;
        } catch (e) {
            // Block automatic web reloads while progress may be unsaved.
            Module['storageWarning'] = true;
            return 0;
        } finally {
            if (staged) {
                try { FS.unlink(staged); } catch (e) {}
            }
        }
    }, name, data, size, erase, ENOENT);
}

inline bool browserStore(const char *name, const char *data, size_t size) {
    if (browserCampaign(name)) return browserCommit(name, data, size, false);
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
