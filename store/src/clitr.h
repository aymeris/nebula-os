// Traduction anglaise des outils en ligne de commande (nebula-helper, nebula-system, nebula-cli, nebula-perf).
// Ces programmes n'ont pas de QApplication : ils ne passent pas par L() du store. Ici, en C++ standard
// (nebula-cli n'utilise pas Qt), T("phrase française") renvoie la traduction du dictionnaire
// /usr/share/nebula/i18n/cli-en.json, ou la phrase telle quelle (français, phrase inconnue, fichier absent).
//
// Langue : NEBULA_LANG, puis LANGUAGE, LC_ALL, LC_MESSAGES, LANG (la première définie) ; français si elle
// commence par « fr » ou vaut C / POSIX (comme le store), anglais sinon. Le store transmet sa langue aux
// outils qu'il lance avec LANGUAGE (pkexec garde LANG et LANGUAGE).
// Le dictionnaire est un objet JSON plat {"français": "anglais"} (store/i18n/cli-en.json, vérifié en CI par
// nebula-i18n --cli --check) ; NEBULA_CLI_DICT désigne un autre fichier (tests), sauf pour root.
//
// Coût : en français, rien (ni lecture ni allocation). En anglais, une lecture du fichier au premier T(),
// décodé sur place dans un seul tampon (chaque chaîne terminée par \0), puis une table de hachage à
// adressage ouvert (FNV-1a, sondage linéaire) : chaque T() = un hachage et une comparaison, sans copie.
// T() n'est pas développé en ligne : un simple appel à chacun des ~600 endroits où il sert.
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>
#ifndef _WIN32
#include <unistd.h>
#endif

#ifdef _MSC_VER  // getenv / fopen : « non sûrs » pour la CRT de Microsoft seulement (nebula-i18n sous Windows)
#pragma warning(push)
#pragma warning(disable : 4996)
#define CLITR_NOINLINE __declspec(noinline)
#else
#define CLITR_NOINLINE __attribute__((noinline))
#endif

namespace clitr {

inline bool english() {
    static const bool en = [] {
        for (const char* var : {"NEBULA_LANG", "LANGUAGE", "LC_ALL", "LC_MESSAGES", "LANG"}) {
            const char* v = std::getenv(var);
            if (!v || !*v) continue;
            const std::string_view s(v);
            return !(s.substr(0, 2) == "fr" || s == "C" || s.substr(0, 2) == "C." || s == "POSIX");
        }
        return false;
    }();
    return en;
}

// Dictionnaire décodé sur place. Non copiable ni déplaçable : les clés et valeurs pointent dans m_buf.
class Dict {
public:
    explicit Dict(std::string data) : m_buf(std::move(data)) {
        std::vector<Slot> rows;
        size_t pos = 0;
        if (!parse(pos, rows)) return;  // mal formé : aucune traduction plutôt qu'une traduction fausse
        size_t cap = 16;
        while (cap < rows.size() * 2) cap <<= 1;  // remplissage ≤ 50 % : sondages courts
        m_slots.assign(cap, Slot{});
        for (const Slot& r : rows) {
            Slot& s = slot({r.key, r.len});
            if (!s.key) {  // première occurrence gardée (comme un objet JSON lu dans l'ordre)
                s = r;
                ++m_count;
            }
        }
    }
    Dict(const Dict&) = delete;
    Dict& operator=(const Dict&) = delete;

    // Traduction de k (texte UTF-8 exact), ou nullptr.
    const char* find(std::string_view k) const { return m_count ? slot(k).value : nullptr; }
    size_t size() const { return m_count; }

private:
    struct Slot {
        const char* key = nullptr;
        size_t len = 0;
        const char* value = nullptr;
    };

    static uint64_t hash(std::string_view k) {
        uint64_t h = 0xcbf29ce484222325ull;  // FNV-1a 64 bits
        for (const char c : k) h = (h ^ static_cast<unsigned char>(c)) * 0x100000001b3ull;
        return h;
    }
    // Case de k : la sienne, ou la première libre sur son chemin de sondage (la table n'est jamais pleine).
    Slot& slot(std::string_view k) const {
        const size_t mask = m_slots.size() - 1;
        for (size_t i = size_t(hash(k)) & mask;; i = (i + 1) & mask) {
            Slot& s = m_slots[i];
            if (!s.key || (s.len == k.size() && std::memcmp(s.key, k.data(), k.size()) == 0)) return s;
        }
    }

    static int hex(char h) {
        return h >= '0' && h <= '9' ? h - '0' : h >= 'a' && h <= 'f' ? h - 'a' + 10 : h >= 'A' && h <= 'F' ? h - 'A' + 10 : -1;
    }
    bool hex4(size_t at, unsigned& v) const {
        if (at + 4 > m_buf.size()) return false;
        v = 0;
        for (size_t i = at; i < at + 4; ++i) {
            const int d = hex(m_buf[i]);
            if (d < 0) return false;
            v = v * 16 + unsigned(d);
        }
        return true;
    }
    void skip(size_t& pos) const {
        while (pos < m_buf.size() && (m_buf[pos] == ' ' || m_buf[pos] == '\n' || m_buf[pos] == '\r' || m_buf[pos] == '\t')) ++pos;
    }
    // Chaîne JSON à partir de m_buf[pos] (guillemet) : décodée vers l'avant dans m_buf même (le texte décodé
    // n'est jamais plus long que sa forme échappée), terminée par \0.
    bool string(size_t& pos, const char*& out, size_t& len) {
        if (pos >= m_buf.size() || m_buf[pos] != '"') return false;
        char* const start = m_buf.data() + pos + 1;
        char* w = start;
        for (++pos; pos < m_buf.size(); ++pos) {
            const char c = m_buf[pos];
            if (c == '"') {
                out = start;
                len = size_t(w - start);
                *w = '\0';
                ++pos;
                return true;
            }
            if (c != '\\') {
                *w++ = c;
                continue;
            }
            if (++pos >= m_buf.size()) return false;
            switch (m_buf[pos]) {
            case 'n': *w++ = '\n'; break;
            case 't': *w++ = '\t'; break;
            case 'r': *w++ = '\r'; break;
            case 'b': *w++ = '\b'; break;
            case 'f': *w++ = '\f'; break;
            case 'u': {  // \uXXXX (paires de substitution comprises) → UTF-8
                unsigned cp = 0;
                if (!hex4(pos + 1, cp)) return false;
                pos += 4;
                unsigned lo = 0;
                if (cp >= 0xD800 && cp < 0xDC00 && pos + 2 < m_buf.size() && m_buf[pos + 1] == '\\' &&
                    m_buf[pos + 2] == 'u' && hex4(pos + 3, lo) && lo >= 0xDC00 && lo < 0xE000) {
                    cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                    pos += 6;
                }
                if (cp < 0x80) {
                    *w++ = char(cp);
                } else if (cp < 0x800) {
                    *w++ = char(0xC0 | (cp >> 6));
                    *w++ = char(0x80 | (cp & 0x3F));
                } else if (cp < 0x10000) {
                    *w++ = char(0xE0 | (cp >> 12));
                    *w++ = char(0x80 | ((cp >> 6) & 0x3F));
                    *w++ = char(0x80 | (cp & 0x3F));
                } else {
                    *w++ = char(0xF0 | (cp >> 18));
                    *w++ = char(0x80 | ((cp >> 12) & 0x3F));
                    *w++ = char(0x80 | ((cp >> 6) & 0x3F));
                    *w++ = char(0x80 | (cp & 0x3F));
                }
                break;
            }
            default: *w++ = m_buf[pos];  // \" \\ \/
            }
        }
        return false;
    }
    // Objet JSON plat de chaînes ; toute autre forme est refusée.
    bool parse(size_t& pos, std::vector<Slot>& rows) {
        rows.reserve(m_buf.size() / 96 + 8);
        skip(pos);
        if (pos >= m_buf.size() || m_buf[pos++] != '{') return false;
        skip(pos);
        if (pos < m_buf.size() && m_buf[pos] == '}') return true;
        for (;;) {
            Slot r;
            const char* v = nullptr;
            size_t vlen = 0;
            skip(pos);
            if (!string(pos, r.key, r.len)) return false;
            skip(pos);
            if (pos >= m_buf.size() || m_buf[pos++] != ':') return false;
            skip(pos);
            if (!string(pos, v, vlen)) return false;
            r.value = v;
            rows.push_back(r);
            skip(pos);
            if (pos < m_buf.size() && m_buf[pos] == ',') {
                ++pos;
                continue;
            }
            return pos < m_buf.size() && m_buf[pos] == '}';
        }
    }

    std::string m_buf;
    mutable std::vector<Slot> m_slots;  // puissance de 2 ; mutable pour slot() const (jamais modifiée après)
    size_t m_count = 0;
};

inline std::string readDict() {
    const char* path = "/usr/share/nebula/i18n/cli-en.json";
    const char* custom = std::getenv("NEBULA_CLI_DICT");
#ifndef _WIN32
    if (::geteuid() == 0) custom = nullptr;  // root : seulement le dictionnaire installé
#endif
    if (custom && *custom) path = custom;
    std::string data;
    if (FILE* f = std::fopen(path, "rb")) {
        if (std::fseek(f, 0, SEEK_END) == 0) {
            const long n = std::ftell(f);
            if (n > 0 && n <= 4L * 1024 * 1024 && std::fseek(f, 0, SEEK_SET) == 0) {
                data.resize(size_t(n));
                data.resize(std::fread(data.data(), 1, data.size(), f));
            }
        }
        std::fclose(f);
    }
    return data;
}

inline const Dict& dict() {
    static const Dict d(readDict());
    return d;
}

// Phrase traduite si l'anglais est demandé et connu, sinon la phrase française telle quelle.
// Le pointeur renvoyé reste valable jusqu'à la fin du programme. format_arg : printf(T("%s…"), x)
// reste vérifié par le compilateur comme un format littéral (-Wformat, -Wformat-security).
#if defined(__GNUC__)
__attribute__((format_arg(1)))
#endif
CLITR_NOINLINE inline const char* T(const char* fr) {
    if (!fr || !english()) return fr;
    const char* en = dict().find(fr);
    return en ? en : fr;
}

}  // namespace clitr

#undef CLITR_NOINLINE
#ifdef _MSC_VER
#pragma warning(pop)
#endif

using clitr::T;
