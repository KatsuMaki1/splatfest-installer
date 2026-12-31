// Everything that is not drawing: what to download, how to unpack it, what is already on the SD card.
#pragma once
#include <curl/curl.h>
#include <zlib.h>
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <functional>
#include <string>
#include <vector>

#ifdef _WIN32
#define mkdir(path, mode) mkdir(path)
#endif

using std::string;
using std::vector;
using Data = vector<unsigned char>;
using Progress = std::function<bool(double)>;   // 0..1, return false to abort
static double received;                          // bytes of the current download

static bool french = true;                       // follows the console language, English for every other one
static const char *L(const char *fr, const char *en) { return french ? fr : en; }

struct Region { const char *name, *title; unsigned long long id; };
static const Region REGIONS[] = {
    {"Europe", "0005000010176A00", 0x0005000010176A00ULL},
    {"USA",    "0005000010176900", 0x0005000010176900ULL},
    {"Japan",  "0005000010162B00", 0x0005000010162B00ULL},
};

// The Splatfest mod (gamebanana.com/mods/767580): change the URL and name here for the next one.
static const char *MOD_URL = "https://gamebanana.com/dl/1965514", *MOD_NAME = "FrostyFest 2 (Splat1._.Fest)",
                  *MOD_FOLDER = "ProtariumSplatfest";

enum { REDIRECT, SDCAFIINE, NOHASH, MOD, PARTS };
struct Part { const char *name, *source, *url, *match, *dir, *file; };
static const Part PART[PARTS] = {
    {"ContentRedirectionModule", "GitHub wiiu-env", "https://github.com/wiiu-env/ContentRedirectionModule/releases/download/v0.2.9/ContentRedirectionModule_v0_2_9.zip", "contentredirection", "modules", ".wms"},
    {"SDCafiine", "GitHub wiiu-env", "https://github.com/wiiu-env/sdcafiine_plugin/releases/download/v0.1.6/sdcafiine_v0_1_6.zip", "sdcafiine", "plugins", ".wps"},
    {"NoHash", "GameBanana (vyrval)", "https://gamebanana.com/dl/1408060", "nohash", "plugins", ".wps"},
    {MOD_NAME, "GameBanana (Th3OctoG1rl), 160 MB", MOD_URL, nullptr, nullptr, nullptr},
};

static string lower(string s) { for (char &c : s) c = tolower((unsigned char)c); return s; }
static bool isDir(const string &p) { struct stat s; return stat(p.c_str(), &s) == 0 && S_ISDIR(s.st_mode); }

static vector<string> list(const string &path) {
    vector<string> out;
    if (DIR *d = opendir(path.c_str())) {
        while (dirent *e = readdir(d)) if (e->d_name[0] != '.') out.push_back(e->d_name);
        closedir(d);
    }
    std::sort(out.begin(), out.end(), [](const string &a, const string &b) { return lower(a) < lower(b); });
    return out;
}

// Aroma environments on the card: any folder with plugins/ or modules/, except Tiramisu.
static vector<string> environments(const string &sd) {
    vector<string> out;
    string base = sd + "/wiiu/environments/";
    for (const string &n : list(base))
        if (lower(n) != "tiramisu" && lower(n) != "installer" && (isDir(base + n + "/plugins") || (lower(n).find("aroma") != string::npos && isDir(base + n))))
            out.push_back(n);
    return out;
}

static bool present(const string &sd, const string &env, int part) {
    const Part &p = PART[part];
    for (const string &n : list(sd + "/wiiu/environments/" + env + "/" + p.dir)) {
        string l = lower(n);
        if (l.find(p.match) != string::npos && l.size() > 4 && l.compare(l.size() - 4, 4, p.file) == 0) return true;
    }
    return false;
}

static string modDir(const string &sd, int region) { return sd + "/wiiu/sdcafiine/" + REGIONS[region].title + "/" + MOD_FOLDER; }
static bool modInstalled(const string &sd, int region) { return isDir(modDir(sd, region) + "/content"); }
// Other SDCafiine packs for the same game: they can replace the same files.
static vector<string> otherMods(const string &sd, int region) {
    vector<string> out;
    for (const string &n : list(sd + "/wiiu/sdcafiine/" + REGIONS[region].title)) if (n != MOD_FOLDER) out.push_back(n);
    return out;
}

static void mkdirs(const string &path, size_t from) {   // every folder above path
    for (size_t p = from; (p = path.find('/', p)) != string::npos; p++) mkdir(path.substr(0, p).c_str(), 0777);
}
static void removeTree(const string &p) {
    if (!isDir(p)) { remove(p.c_str()); return; }
    for (const string &n : list(p)) removeTree(p + "/" + n);
    rmdir(p.c_str());
}

// Straight to a file: the mod is far too big to keep in memory.
static string download(const char *url, const string &ca, const string &path, const Progress &progress) {
    struct Ctx { FILE *out; bool full; curl_off_t have; const Progress *progress; } ctx{nullptr, false, 0, &progress};
    received = 0;
    static Data certs;                           // mbedTLS on the Wii U cannot open the file by path, so curl gets the bytes
    if (certs.empty())
        if (FILE *f = fopen(ca.c_str(), "rb")) {
            unsigned char buf[4096]; size_t n;
            while ((n = fread(buf, 1, sizeof buf, f)) > 0) certs.insert(certs.end(), buf, buf + n);
            fclose(f);
        }
    if (certs.empty()) return L("certificats introuvables dans l'appli", "certificates missing from the app");
    curl_blob blob{certs.data(), certs.size(), CURL_BLOB_NOCOPY};
    CURL *c = curl_easy_init();
    if (!c) return L("curl indisponible", "curl unavailable");
    curl_easy_setopt(c, CURLOPT_URL, url);
    curl_easy_setopt(c, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(c, CURLOPT_PROTOCOLS_STR, "https");
    curl_easy_setopt(c, CURLOPT_REDIR_PROTOCOLS_STR, "https");
    curl_easy_setopt(c, CURLOPT_CAINFO, nullptr);       // drop the path built into libcurl, it does not exist on the console
    curl_easy_setopt(c, CURLOPT_CAPATH, nullptr);
    char detail[CURL_ERROR_SIZE] = "";
    curl_easy_setopt(c, CURLOPT_ERRORBUFFER, detail);
    curl_easy_setopt(c, CURLOPT_CAINFO_BLOB, &blob);   // plugins are code: the certificate is always checked
    curl_easy_setopt(c, CURLOPT_USERAGENT, "SplatfestInstaller/1.0");
    curl_easy_setopt(c, CURLOPT_FAILONERROR, 1L);
    curl_easy_setopt(c, CURLOPT_CONNECTTIMEOUT, 20L);
    curl_easy_setopt(c, CURLOPT_LOW_SPEED_LIMIT, 100L);
    curl_easy_setopt(c, CURLOPT_LOW_SPEED_TIME, 30L);
    curl_easy_setopt(c, CURLOPT_NOPROGRESS, 0L);
    curl_easy_setopt(c, CURLOPT_XFERINFODATA, &ctx);
    curl_easy_setopt(c, CURLOPT_XFERINFOFUNCTION, +[](void *u, curl_off_t total, curl_off_t now, curl_off_t, curl_off_t) -> int {
        const Ctx &x = *(Ctx *)u;   // curl counts from the resume point
        received = (double)(x.have + now);
        return (*x.progress)(total > 0 ? received / (x.have + total) : 0) ? 0 : 1;
    });
    curl_easy_setopt(c, CURLOPT_WRITEDATA, &ctx);
    curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, +[](char *p, size_t s, size_t n, void *u) -> size_t {
        Ctx &x = *(Ctx *)u;
        size_t w = fwrite(p, 1, s * n, x.out);
        x.full = w != s * n;
        return w;
    });
    // GameBanana's file servers are slow and drop big transfers: pick up where it stopped, give up after 3 tries that bring nothing.
    CURLcode r = CURLE_OK;
    for (int empty = 0; empty < 3;) {
        if (!(ctx.out = fopen(path.c_str(), ctx.have ? "ab" : "wb"))) { ctx.full = true; r = CURLE_WRITE_ERROR; break; }
        setvbuf(ctx.out, nullptr, _IOFBF, 1 << 18);
        curl_easy_setopt(c, CURLOPT_RESUME_FROM_LARGE, ctx.have);
        r = curl_easy_perform(c);
        long size = ftell(ctx.out);
        if (fclose(ctx.out) != 0) { ctx.full = true; r = CURLE_WRITE_ERROR; }
        if (ctx.full || r == CURLE_OK || r == CURLE_ABORTED_BY_CALLBACK || r == CURLE_PEER_FAILED_VERIFICATION || !progress(0)) break;
        if (r == CURLE_RANGE_ERROR) { ctx.have = 0; empty++; continue; }   // server refused to resume: start over
        curl_off_t got = size > ctx.have ? size : ctx.have;
        empty = got > ctx.have ? 0 : empty + 1;
        ctx.have = got;
    }
    curl_easy_cleanup(c);
    if (ctx.full) return L("écriture impossible (carte SD pleine ?)", "cannot write (SD card full?)");
    return r == CURLE_OK ? "" : detail[0] ? detail : curl_easy_strerror(r);
}

// A file unpacked in the staging folder, waiting to be moved to its place.
struct Staged { string from, to; };

// Minimal zip reader (stored + deflate), file to file. keep() returns the output path of an entry, or "" to skip it.
static string unzip(const string &zip, const string &stage, const std::function<string(const string &)> &keep, vector<Staged> &out, const Progress &progress) {
    const char *bad = L("archive abîmée", "damaged archive");
    FILE *z = fopen(zip.c_str(), "rb");
    if (!z) return bad;
    struct Close { FILE *f; ~Close() { fclose(f); } } closer{z};
    auto read = [&](long o, Data &d) { return fseek(z, o, SEEK_SET) == 0 && fread(d.data(), 1, d.size(), z) == d.size(); };
    auto u16 = [](const unsigned char *p) { return (uint32_t)(p[0] | p[1] << 8); };
    auto u32 = [&](const unsigned char *p) { return u16(p) | u16(p + 2) << 16; };
    if (fseek(z, 0, SEEK_END)) return bad;
    long length = ftell(z);
    Data tail(std::min(length, 66000L));
    if (tail.size() < 22 || !read(length - tail.size(), tail)) return bad;
    size_t end = tail.size() - 22;
    while (u32(&tail[end]) != 0x06054b50) { if (!end) return L("ce n'est pas une archive zip", "not a zip archive"); end--; }
    uint32_t count = u16(&tail[end + 10]), dirSize = u32(&tail[end + 12]), dirAt = u32(&tail[end + 16]);
    if (dirSize > 8u << 20 || (long)(dirAt + dirSize) > length) return bad;
    Data dir(dirSize), in(1 << 17), buf(1 << 18);
    if (!read(dirAt, dir)) return bad;
    size_t o = 0, found = 0;
    double total = 0, done = 0;
    for (int pass = 0; pass < 2; pass++, o = 0)   // first pass: size of what will be written, for the progress bar
        for (uint32_t i = 0; i < count; i++) {
            if (o + 46 > dir.size() || u32(&dir[o]) != 0x02014b50) return bad;
            const unsigned char *h = &dir[o];
            uint32_t method = u16(h + 10), crc = u32(h + 16), csize = u32(h + 20), size = u32(h + 24), nlen = u16(h + 28), local = u32(h + 42);
            if (o + 46 + nlen > dir.size()) return bad;
            string name((const char *)h + 46, nlen);
            o += 46 + nlen + u16(h + 30) + u16(h + 32);
            if (name.empty() || name.back() == '/') continue;
            string dest = keep(name);
            if (dest.empty()) continue;
            if (dest.find("..") != string::npos || dest[0] == '/' || dest.find('\\') != string::npos) return L("chemin interdit dans l'archive", "forbidden path in the archive");
            if (size > 512u << 20) return bad;
            if (!pass) { total += size; continue; }
            Data lh(30);
            if (!read(local, lh) || fseek(z, local + 30 + u16(&lh[26]) + u16(&lh[28]), SEEK_SET)) return bad;
            string path = stage + "/" + dest;
            mkdirs(path, stage.size() - 1);
            FILE *f = fopen(path.c_str(), "wb");
            if (!f) return L("écriture impossible sur la carte SD", "cannot write to the SD card");
            z_stream s{};
            if (method != 0 && (method != 8 || inflateInit2(&s, -MAX_WBITS) != Z_OK)) { fclose(f); return L("compression zip non gérée", "unsupported zip compression"); }
            uint32_t left = csize, written = 0, sum = crc32(0, nullptr, 0);
            const char *err = nullptr;
            int zr = Z_OK;
            auto put = [&](const unsigned char *p, size_t n) {
                if (fwrite(p, 1, n, f) != n) return false;
                sum = crc32(sum, p, n); written += n; done += n;
                return true;
            };
            while (left && !err && zr != Z_STREAM_END) {
                size_t n = std::min<size_t>(left, in.size());
                if (fread(in.data(), 1, n, z) != n) { err = bad; break; }
                left -= n;
                if (method == 0) { if (!put(in.data(), n)) err = L("écriture impossible (carte SD pleine ?)", "cannot write (SD card full?)"); }
                else {
                    s.next_in = in.data(); s.avail_in = n;
                    do {
                        s.next_out = buf.data(); s.avail_out = buf.size();
                        zr = inflate(&s, Z_NO_FLUSH);
                        if (zr != Z_OK && zr != Z_STREAM_END && zr != Z_BUF_ERROR) { err = L("décompression impossible", "cannot decompress"); break; }
                        if (!put(buf.data(), buf.size() - s.avail_out)) { err = L("écriture impossible (carte SD pleine ?)", "cannot write (SD card full?)"); break; }
                    } while (!s.avail_out && zr != Z_STREAM_END);
                }
                progress(total ? done / total : 0);
            }
            if (method == 8) inflateEnd(&s);
            if (fclose(f) != 0 && !err) err = L("écriture impossible (carte SD pleine ?)", "cannot write (SD card full?)");
            if (!err && (written != size || sum != crc)) err = L("fichier corrompu (CRC)", "corrupted file (CRC)");
            if (err) return err;
            out.push_back({path, dest});
            found++;
        }
    return found ? "" : L("fichier attendu absent de l'archive", "expected file missing from the archive");
}

static string unpack(int part, const string &zip, const string &stage, const string &sd, const string &env, int region, vector<Staged> &out, const Progress &progress) {
    return unzip(zip, stage, [&](const string &name) -> string {
        if (part == MOD) {   // "<anything>/content/Pack/Static.pack" -> <mod folder>/content/Pack/Static.pack
            size_t p = ("/" + name).find("/content/");
            return p == string::npos ? "" : modDir(sd, region).substr(sd.size() + 1) + "/" + name.substr(p);
        }
        const Part &pt = PART[part];
        string base = name.substr(name.find_last_of('/') + 1), l = lower(base);
        if (l.size() < 4 || l.compare(l.size() - 4, 4, pt.file)) return "";
        return "wiiu/environments/" + env + "/" + pt.dir + "/" + base;
    }, out, progress);
}

// Everything is unpacked and checked by now: only renames are left. The old version of the mod goes away as a whole.
static string commit(const string &stage, const string &sd, int region, const vector<Staged> &files) {
    const char *err = L("écriture impossible sur la carte SD", "cannot write to the SD card");
    string mod = modDir(sd, region), rel = mod.substr(sd.size() + 1);
    for (const Staged &f : files) {
        if (f.to.compare(0, rel.size() + 1, rel + "/") == 0) continue;
        string path = sd + "/" + f.to;
        mkdirs(path, sd.size() + 1);
        remove(path.c_str());
        if (rename(f.from.c_str(), path.c_str())) return err;
    }
    if (!isDir(stage + "/" + rel)) return "";
    mkdirs(mod, sd.size() + 1);
    removeTree(mod);
    return rename((stage + "/" + rel).c_str(), mod.c_str()) ? err : "";
}
