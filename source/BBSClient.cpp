#include "BBSClient.h"
#include "logger.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include <cctype>

#if defined(__ORBIS__) || defined(__PS4__)
#include <orbis/Http.h>
#include <orbis/Ssl.h>
#include <orbis/Net.h>
#include <orbis/Sysmodule.h>
#else
#include <curl/curl.h>
#endif

#include <iostream>
#include <fstream>
#include <algorithm>

using namespace std;

#if !defined(__ORBIS__) && !defined(__PS4__)
static size_t write_file_callback(void *ptr, size_t size, size_t nmemb, void *stream) {
    FILE* file = (FILE*)stream;
    return fwrite(ptr, size, nmemb, file);
}

static size_t write_string_callback(void *ptr, size_t size, size_t nmemb, void *userp) {
    string* out = (string*)userp;
    size_t bytes = size * nmemb;
    if (out->size() + bytes > 512 * 1024) {
        bytes = (512 * 1024 > out->size()) ? (512 * 1024 - out->size()) : 0;
    }
    if (bytes > 0) {
        out->append((const char*)ptr, bytes);
    }
    return size * nmemb;
}
#else
static int s_libnetMemId = 0, s_libhttpCtxId = 0, s_libsslCtxId = 0;

static int skipSslCallback(int libsslId, unsigned int verifyErr, void * const sslCert[], int certNum, void *userArg) {
    return 1;
}

static bool ps4_http_init() {
    if (s_libnetMemId != 0 && s_libhttpCtxId != 0) return true;

    sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_NET);
    sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_HTTP);
    sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_SSL);

    sceNetInit();
    s_libnetMemId = sceNetPoolCreate("netPool", 4 * 1024, 0);
    if (s_libnetMemId < 0) return false;

    s_libsslCtxId = sceSslInit(SSL_POOLSIZE);
    if (s_libsslCtxId < 0) return false;

    s_libhttpCtxId = sceHttpInit(s_libnetMemId, s_libsslCtxId, LIBHTTP_POOLSIZE);
    if (s_libhttpCtxId < 0) return false;

    return true;
}

static bool ps4_http_download(const char* url, const char* destPath) {
    if (!ps4_http_init()) return false;

    int tpl = sceHttpCreateTemplate(s_libhttpCtxId, "Mozilla/5.0 (PLAYSTATION 4; PicoPlay)", ORBIS_HTTP_VERSION_1_1, 1);
    if (tpl < 0) return false;

    sceHttpsSetSslCallback(tpl, skipSslCallback, NULL);

    int conn = sceHttpCreateConnectionWithURL(tpl, url, 1);
    if (conn < 0) {
        sceHttpDeleteTemplate(tpl);
        return false;
    }

    int req = sceHttpCreateRequestWithURL(conn, ORBIS_METHOD_GET, url, 0);
    if (req < 0) {
        sceHttpDeleteConnection(conn);
        sceHttpDeleteTemplate(tpl);
        return false;
    }

    int ret = sceHttpSendRequest(req, NULL, 0);
    if (ret < 0) {
        sceHttpDeleteRequest(req);
        sceHttpDeleteConnection(conn);
        sceHttpDeleteTemplate(tpl);
        return false;
    }

    int32_t statusCode = 0;
    sceHttpGetStatusCode(req, &statusCode);
    if (statusCode != 200) {
        sceHttpDeleteRequest(req);
        sceHttpDeleteConnection(conn);
        sceHttpDeleteTemplate(tpl);
        return false;
    }

    FILE* fp = fopen(destPath, "wb");
    if (!fp) {
        sceHttpDeleteRequest(req);
        sceHttpDeleteConnection(conn);
        sceHttpDeleteTemplate(tpl);
        return false;
    }

    uint8_t buf[16 * 1024];
    bool ok = true;
    while (1) {
        int readBytes = sceHttpReadData(req, buf, sizeof(buf));
        if (readBytes < 0) {
            ok = false;
            break;
        }
        if (readBytes == 0) break;
        if (fwrite(buf, 1, readBytes, fp) != (size_t)readBytes) {
            ok = false;
            break;
        }
    }

    fclose(fp);
    sceHttpDeleteRequest(req);
    sceHttpDeleteConnection(conn);
    sceHttpDeleteTemplate(tpl);
    return ok;
}

static bool ps4_http_get_string(const char* url, string& outBody) {
    if (!ps4_http_init()) return false;
    outBody.clear();

    int tpl = sceHttpCreateTemplate(s_libhttpCtxId, "Mozilla/5.0 (PLAYSTATION 4; PicoPlay)", ORBIS_HTTP_VERSION_1_1, 1);
    if (tpl < 0) return false;

    sceHttpsSetSslCallback(tpl, skipSslCallback, NULL);

    int conn = sceHttpCreateConnectionWithURL(tpl, url, 1);
    if (conn < 0) {
        sceHttpDeleteTemplate(tpl);
        return false;
    }

    int req = sceHttpCreateRequestWithURL(conn, ORBIS_METHOD_GET, url, 0);
    if (req < 0) {
        sceHttpDeleteConnection(conn);
        sceHttpDeleteTemplate(tpl);
        return false;
    }

    int ret = sceHttpSendRequest(req, NULL, 0);
    if (ret < 0) {
        sceHttpDeleteRequest(req);
        sceHttpDeleteConnection(conn);
        sceHttpDeleteTemplate(tpl);
        return false;
    }

    int32_t statusCode = 0;
    sceHttpGetStatusCode(req, &statusCode);
    if (statusCode != 200) {
        sceHttpDeleteRequest(req);
        sceHttpDeleteConnection(conn);
        sceHttpDeleteTemplate(tpl);
        return false;
    }

    char buf[8192];
    bool ok = true;
    while (outBody.size() < 512 * 1024) {
        int readBytes = sceHttpReadData(req, buf, sizeof(buf));
        if (readBytes < 0) {
            ok = false;
            break;
        }
        if (readBytes == 0) break;
        outBody.append(buf, (size_t)readBytes);
    }

    sceHttpDeleteRequest(req);
    sceHttpDeleteConnection(conn);
    sceHttpDeleteTemplate(tpl);
    return ok && !outBody.empty();
}
#endif

string BBSClient::CleanLid(const string& rawLid) {
    string cleaned = rawLid;
    // Trim leading whitespace and '#'
    size_t start = cleaned.find_first_not_of(" \t\r\n#");
    if (start != string::npos) {
        cleaned = cleaned.substr(start);
    } else {
        return "";
    }
    // Trim trailing whitespace
    size_t end = cleaned.find_last_not_of(" \t\r\n");
    if (end != string::npos) {
        cleaned = cleaned.substr(0, end + 1);
    }
    return cleaned;
}

string BBSClient::GetCartUrlFromLid(const string& rawLid) {
    string lid = CleanLid(rawLid);
    if (lid.empty()) return "";

    // If full URL was provided, return directly
    if (lid.rfind("http://", 0) == 0 || lid.rfind("https://", 0) == 0) {
        return lid;
    }
    
    // Check if purely numeric
    bool isNumeric = true;
    for (char c : lid) {
        if (!isdigit(c)) {
            isNumeric = false;
            break;
        }
    }

    string prefix;
    if (isNumeric) {
        long idVal = atol(lid.c_str());
        prefix = to_string(idVal / 10000);
    } else {
        prefix = lid.substr(0, 2);
    }

    return "https://www.lexaloffle.com/bbs/cposts/" + prefix + "/" + lid + ".p8.png";
}

bool BBSClient::DownloadCart(const string& url, const string& destinationPath) {
    Logger_Write("BBSClient: Downloading %s to %s\n", url.c_str(), destinationPath.c_str());

#if defined(__ORBIS__) || defined(__PS4__)
    bool success = ps4_http_download(url.c_str(), destinationPath.c_str());
    if (!success) {
        Logger_Write("BBSClient: PS4 HTTP download failed\n");
        unlink(destinationPath.c_str());
        return false;
    }
#else
    CURL* curl = curl_easy_init();
    if (!curl) {
        Logger_Write("BBSClient: curl_easy_init() failed\n");
        return false;
    }

    FILE* fp = fopen(destinationPath.c_str(), "wb");
    if (!fp) {
        Logger_Write("BBSClient: Cannot open destination file %s\n", destinationPath.c_str());
        curl_easy_cleanup(curl);
        return false;
    }

    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_file_callback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, fp);
    curl_easy_setopt(curl, CURLOPT_USERAGENT, "PicoPlay/1.0 (Homebrew by birth1mark)");
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 15L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L);

    CURLcode res = curl_easy_perform(curl);
    long http_code = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &http_code);

    fclose(fp);
    curl_easy_cleanup(curl);

    if (res != CURLE_OK || http_code != 200) {
        Logger_Write("BBSClient: Download failed with CURL error: %s (HTTP %ld)\n", curl_easy_strerror(res), http_code);
        unlink(destinationPath.c_str()); // delete incomplete file
        return false;
    }
#endif

    // Verify file format header: must be PNG (\x89PNG) or text (.p8 header)
    FILE* checkFp = fopen(destinationPath.c_str(), "rb");
    if (checkFp) {
        unsigned char header[8] = {0};
        size_t bytesRead = fread(header, 1, 8, checkFp);
        fclose(checkFp);

        bool isPng = (bytesRead >= 4 && header[0] == 0x89 && header[1] == 'P' && header[2] == 'N' && header[3] == 'G');
        bool isP8 = (bytesRead >= 6 && memcmp(header, "pico-8", 6) == 0);

        if (!isPng && !isP8) {
            Logger_Write("BBSClient: Downloaded file is not a valid PICO-8 cartridge! Discarding.\n");
            unlink(destinationPath.c_str());
            return false;
        }
    }

    Logger_Write("BBSClient: Download successful (%s)\n", destinationPath.c_str());
    return true;
}

bool BBSClient::DownloadCartByLid(const string& lid, const string& targetFilename, const string& cartsDirectory) {
    string clean = CleanLid(lid);
    string url = GetCartUrlFromLid(clean);
    string fullPath = cartsDirectory + "/" + targetFilename;
    if (DownloadCart(url, fullPath)) {
        return true;
    }
    // Fallback to Lexaloffle get_cart.php endpoint (handles numeric BBS cart IDs reliably)
    if (!clean.empty() && clean.rfind("http://", 0) != 0 && clean.rfind("https://", 0) != 0) {
        string fallbackUrl = "https://www.lexaloffle.com/bbs/get_cart.php?cat=7&lid=" + clean;
        return DownloadCart(fallbackUrl, fullPath);
    }
    return false;
}

static string url_encode_query(const string& s) {
    string out;
    const char* hex = "0123456789ABCDEF";
    for (unsigned char c : s) {
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
            (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.') {
            out += (char)c;
        } else if (c == ' ') {
            out += "%20";
        } else {
            out += '%';
            out += hex[(c >> 4) & 0x0F];
            out += hex[c & 0x0F];
        }
    }
    return out;
}

static string sanitize_ascii(const string& raw, size_t maxLen) {
    string out;
    for (unsigned char c : raw) {
        if (c >= 32 && c <= 126) {
            out += (char)c;
            if (out.size() >= maxLen) break;
        }
    }
    size_t start = out.find_first_not_of(' ');
    if (start == string::npos) return "";
    size_t end = out.find_last_not_of(' ');
    return out.substr(start, end - start + 1);
}

vector<BBSCartItem> BBSClient::SearchCarts(const string& query, const string& cartsDirectory) {
    vector<BBSCartItem> results;
    string trimmed = CleanLid(query);
    if (trimmed.empty()) return results;

    string url = "https://www.lexaloffle.com/bbs/lister.php?use_hxc=1&cat=7&sub=2&mode=carts&orderby=featured&search=" +
                 url_encode_query(trimmed);
    Logger_Write("BBSClient: Searching BBS: %s\n", url.c_str());

    string body;
#if defined(__ORBIS__) || defined(__PS4__)
    if (!ps4_http_get_string(url.c_str(), body)) {
        Logger_Write("BBSClient: PS4 HTTP search failed\n");
        return results;
    }
#else
    CURL* curl = curl_easy_init();
    if (!curl) return results;
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_string_callback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &body);
    curl_easy_setopt(curl, CURLOPT_USERAGENT, "PicoPlay/1.1 (Homebrew by birth1mark)");
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 10L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L);
    CURLcode res = curl_easy_perform(curl);
    long http_code = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &http_code);
    curl_easy_cleanup(curl);
    if (res != CURLE_OK || http_code != 200 || body.empty()) {
        Logger_Write("BBSClient: CURL search failed (HTTP %ld)\n", http_code);
        return results;
    }
#endif

    // Parse Lexaloffle pdat=[ ... ]; array entries:
    // ['pid', num, `Title`, "/bbs/thumbs/pico12345.png", w, h, "date", uid, "author", ...]
    size_t pdatPos = body.find("pdat=[");
    if (pdatPos == string::npos) return results;
    size_t pdatEnd = body.find("];", pdatPos);
    if (pdatEnd == string::npos) pdatEnd = body.size();

    size_t cursor = pdatPos;
    while (cursor < pdatEnd && results.size() < 16) {
        size_t thumbPos = body.find("/bbs/thumbs/pico", cursor);
        if (thumbPos == string::npos || thumbPos >= pdatEnd) break;

        // Extract numeric cart LID right after "pico"
        size_t idStart = thumbPos + 16;
        size_t idEnd = idStart;
        while (idEnd < pdatEnd && isdigit((unsigned char)body[idEnd])) {
            idEnd++;
        }
        string lid = body.substr(idStart, idEnd - idStart);
        cursor = idEnd + 1;
        if (lid.empty()) continue;

        // Deduplicate
        bool dup = false;
        for (const auto& existing : results) {
            if (existing.id == lid) { dup = true; break; }
        }
        if (dup) continue;

        // Extract title backwards between backticks right before thumbPos
        string title = "BBS Cart " + lid;
        size_t closeTick = body.rfind('`', thumbPos);
        if (closeTick != string::npos && closeTick > pdatPos) {
            size_t openTick = body.rfind('`', closeTick - 1);
            if (openTick != string::npos && openTick >= pdatPos && closeTick > openTick + 1) {
                string parsed = sanitize_ascii(body.substr(openTick + 1, closeTick - openTick - 1), 24);
                if (!parsed.empty()) title = parsed;
            }
        }

        // Extract author string: after thumbPos, skip 3 quoted strings (".../pico.png", "YYYY-MM-DD...", "author")
        string author = "BBS Author";
        size_t q = body.find('"', thumbPos); // closing quote of thumb
        if (q != string::npos && q < pdatEnd) {
            size_t d1 = body.find('"', q + 1); // open date
            size_t d2 = (d1 != string::npos) ? body.find('"', d1 + 1) : string::npos; // close date
            size_t a1 = (d2 != string::npos) ? body.find('"', d2 + 1) : string::npos; // open author
            size_t a2 = (a1 != string::npos) ? body.find('"', a1 + 1) : string::npos; // close author
            if (a1 != string::npos && a2 != string::npos && a2 < pdatEnd && a2 > a1 + 1) {
                string parsedAuthor = sanitize_ascii(body.substr(a1 + 1, a2 - a1 - 1), 16);
                if (!parsedAuthor.empty()) author = parsedAuthor;
            }
        }

        string filename = "bbs_" + lid + ".p8.png";
        bool exists = IsCartDownloaded(filename, cartsDirectory);
        results.push_back({
            lid,
            title,
            author,
            "BBS Search",
            filename,
            "https://www.lexaloffle.com/bbs/get_cart.php?cat=7&lid=" + lid,
            exists
        });
    }

    return results;
}

bool BBSClient::IsCartDownloaded(const string& filename, const string& cartsDirectory) {
    string fullPath = cartsDirectory + "/" + filename;
    struct stat st;
    return (stat(fullPath.c_str(), &st) == 0 && st.st_size > 0);
}

vector<BBSCartItem> BBSClient::GetFeaturedCarts(const string& cartsDirectory) {
    struct PredefinedCart {
        const char* id;
        const char* title;
        const char* author;
        const char* category;
        const char* filename;
    };

    static const PredefinedCart list[] = {
        {"11925", "Celeste Classic", "Maddy & Noel", "Platformer", "bbs_celeste.p8.png"},
        {"celeste_classic_2-5", "Celeste 2", "Noel & Maddy", "Platformer", "bbs_celeste2.p8.png"},
        {"slipways-1", "Slipways", "krajzeg", "Strategy", "bbs_slipways.p8.png"},
        {"53161", "Mistigri", "B. Soule", "Metroidvania", "bbs_mistigri.p8.png"},
        {"54521", "Mai-Chan Buns", "Krystman", "Puzzle", "bbs_maichan.p8.png"},
        {"beckon_the_hellspawn-2", "Hellspawn", "MarcG", "Survivors", "bbs_hellspawn.p8.png"},
        {"dank_tomb-0", "Dank Tomb", "lucatron", "Puzzle Plat", "bbs_danktomb.p8.png"},
        {"digable_planetoids-0", "Dig Planetoids", "zep", "Arcade Action", "bbs_planetoids.p8.png"},
        {"spoopy-0", "Low Mem Sky", "Liquidream", "Space Sim", "bbs_lowmemsky.p8.png"},
        {"midnight_blue-1", "Midnight Blue", "Community", "Action", "bbs_midnightblue.p8.png"},
        {"elf_cannon-1", "Elf Cannon", "Community", "Physics", "bbs_elfcannon.p8.png"},
        {"bnl-1", "Blue and Lefty", "Community", "1K Jam", "bbs_bluelefty.p8.png"},
        {"jarlife-1", "Jar Life", "Community", "Simulation", "bbs_jarlife.p8.png"},
        {"blorb-1", "Blorb", "Community", "Arcade", "bbs_blorb.p8.png"},
        {"elf_curling-2", "Elf Curling", "Community", "Sports", "bbs_elfcurling.p8.png"}
    };

    vector<BBSCartItem> result;
    for (const auto& item : list) {
        bool exists = IsCartDownloaded(item.filename, cartsDirectory);
        result.push_back({
            item.id,
            item.title,
            item.author,
            item.category,
            item.filename,
            GetCartUrlFromLid(item.id),
            exists
        });
    }

    return result;
}
