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

// Placeholder mod until the real Splatfest one exists: change the URL, name and folder here.
static const char *MOD_URL = "https://gamebanana.com/dl/1308481", *MOD_NAME = "White & Soft Pink Color Lock",
                  *MOD_FOLDER = "ProtariumSplatfest";

enum { REDIRECT, SDCAFIINE, NOHASH, MOD, PARTS };
struct Part { const char *name, *source, *url, *match, *dir, *file; };
static const Part PART[PARTS] = {
    {"ContentRedirectionModule", "GitHub wiiu-env", "https://github.com/wiiu-env/ContentRedirectionModule/releases/download/v0.2.9/ContentRedirectionModule_v0_2_9.zip", "contentredirection", "modules", ".wms"},
    {"SDCafiine", "GitHub wiiu-env", "https://github.com/wiiu-env/sdcafiine_plugin/releases/download/v0.1.6/sdcafiine_v0_1_6.zip", "sdcafiine", "plugins", ".wps"},
    {"NoHash", "GameBanana (vyrval)", "https://gamebanana.com/dl/1408060", "nohash", "plugins", ".wps"},
    {MOD_NAME, "GameBanana (Accumala)", MOD_URL, nullptr, nullptr, nullptr},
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

static string download(const char *url, const string &ca, Data &out, const Progress &progress) {
    struct Ctx { Data *out; const Progress *progress; } ctx{&out, &progress};
    out.clear(); received = 0;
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
        received = (double)now;
        return (*((Ctx *)u)->progress)(total > 0 ? (double)now / total : 0) ? 0 : 1;
    });
    curl_easy_setopt(c, CURLOPT_WRITEDATA, &ctx);
    curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, +[](char *p, size_t s, size_t n, void *u) -> size_t {
        Data &d = *((Ctx *)u)->out;
        if (d.size() + s * n > 64u << 20) return 0;   // nothing we fetch is near 64 MB
        d.insert(d.end(), p, p + s * n);
        return s * n;
    });
    CURLcode r = CURLE_OK;
    for (int attempt = 0; attempt < 3; attempt++) {   // GameBanana's file servers are sometimes slow to answer
        out.clear(); received = 0;
        r = curl_easy_perform(c);
        if (r == CURLE_OK || r == CURLE_ABORTED_BY_CALLBACK || r == CURLE_PEER_FAILED_VERIFICATION || !progress(0)) break;
    }
    curl_easy_cleanup(c);
    return r == CURLE_OK ? "" : detail[0] ? detail : curl_easy_strerror(r);
}

struct Entry { string name; Data data; };

// Minimal zip reader (stored + deflate). keep() returns the output path of an entry, or "" to skip it.
static string unzip(const Data &z, const std::function<string(const string &)> &keep, vector<Entry> &out) {
    auto u16 = [&](size_t o) { return (uint32_t)(z[o] | z[o + 1] << 8); };
    auto u32 = [&](size_t o) { return u16(o) | u16(o + 2) << 16; };
    if (z.size() < 22) return L("archive vide", "empty archive");
    size_t end = z.size() - 22;
    while (u32(end) != 0x06054b50) { if (!end || z.size() - end > 66000) return L("ce n'est pas une archive zip", "not a zip archive"); end--; }
    size_t o = u32(end + 16), found = 0;
    for (uint32_t i = 0, n = u16(end + 10); i < n; i++) {
        if (o + 46 > z.size() || u32(o) != 0x02014b50) return L("archive abîmée", "damaged archive");
        uint32_t method = u16(o + 10), crc = u32(o + 16), csize = u32(o + 20), size = u32(o + 24), nlen = u16(o + 28);
        size_t local = u32(o + 42), next = o + 46 + nlen + u16(o + 30) + u16(o + 32);
        if (o + 46 + nlen > z.size()) return L("archive abîmée", "damaged archive");
        string name((const char *)&z[o + 46], nlen);
        o = next;
        if (name.empty() || name.back() == '/') continue;
        string dest = keep(name);
        if (dest.empty()) continue;
        if (dest.find("..") != string::npos || dest[0] == '/' || dest.find('\\') != string::npos) return L("chemin interdit dans l'archive", "forbidden path in the archive");
        if (local + 30 > z.size()) return L("archive abîmée", "damaged archive");
        size_t data = local + 30 + u16(local + 26) + u16(local + 28);
        if (data + csize > z.size() || size > 64u << 20) return L("archive abîmée", "damaged archive");
        Entry e{dest, Data(size)};
        if (method == 0 && csize == size) { if (size) memcpy(e.data.data(), &z[data], size); }
        else if (method == 8) {
            z_stream s{};
            if (inflateInit2(&s, -MAX_WBITS) != Z_OK) return L("mémoire insuffisante", "out of memory");
            s.next_in = (Bytef *)&z[data]; s.avail_in = csize; s.next_out = e.data.data(); s.avail_out = size;
            int r = inflate(&s, Z_FINISH);
            inflateEnd(&s);
            if (r != Z_STREAM_END || s.total_out != size) return L("décompression impossible", "cannot decompress");
        } else return L("compression zip non gérée", "unsupported zip compression");
        if (crc32(0, e.data.data(), size) != crc) return L("fichier corrompu (CRC)", "corrupted file (CRC)");
        out.push_back(std::move(e));
        found++;
    }
    return found ? "" : L("fichier attendu absent de l'archive", "expected file missing from the archive");
}

static string unpack(int part, const Data &z, const string &sd, const string &env, int region, vector<Entry> &out) {
    return unzip(z, [&](const string &name) -> string {
        if (part == MOD) {   // "<anything>/content/Pack/Static.pack" -> <mod folder>/content/Pack/Static.pack
            size_t p = ("/" + name).find("/content/");
            return p == string::npos ? "" : modDir(sd, region).substr(sd.size() + 1) + "/" + name.substr(p);
        }
        const Part &pt = PART[part];
        string base = name.substr(name.find_last_of('/') + 1), l = lower(base);
        if (l.size() < 4 || l.compare(l.size() - 4, 4, pt.file)) return "";
        return "wiiu/environments/" + env + "/" + pt.dir + "/" + base;
    }, out);
}

// Writes to a .tmp file first, so a pulled card or a full one never leaves half a plugin behind.
static string save(const string &sd, const Entry &e, const Progress &progress) {
    string path = sd + "/" + e.name, tmp = path + ".tmp";
    for (size_t p = sd.size() + 1; (p = path.find('/', p)) != string::npos; p++) mkdir(path.substr(0, p).c_str(), 0777);
    FILE *f = fopen(tmp.c_str(), "wb");
    if (!f) return L("écriture impossible sur la carte SD", "cannot write to the SD card");
    bool ok = true;
    for (size_t o = 0; ok && o < e.data.size(); o += 1 << 18) {
        size_t n = std::min<size_t>(1 << 18, e.data.size() - o);
        ok = fwrite(&e.data[o], 1, n, f) == n;
        progress((double)(o + n) / e.data.size());
    }
    ok = fclose(f) == 0 && ok;
    if (ok) { remove(path.c_str()); ok = rename(tmp.c_str(), path.c_str()) == 0; }
    if (!ok) remove(tmp.c_str());
    return ok ? "" : L("écriture impossible (carte SD pleine ?)", "cannot write (SD card full?)");
}
