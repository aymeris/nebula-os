// Nébula OS — commandes du terminal, en C++20 sans dépendance (démarrage instantané).
//
// Un seul programme, /usr/lib/nebula/nebula-cli ; chaque commande est un lien dans /usr/bin :
//   img / gif        images et GIF animés dans le terminal (chafa)
//   vid              vidéo dans le terminal (timg)
//   qrc              QR code (lien, texte, partage du Wi-Fi)
//   fond             changer le fond d'écran (et l'écran de verrouillage)
//   palette          couleurs du terminal
//   titre            grand texte en dégradé (figlet)
//   terminal-aide    mode d'emploi de ces commandes
//   osint            liste de la boîte à outils OSINT
//   nebula-live-setup  session live : icône « Installer » et accueil
// Appel direct : nebula-cli <commande> [arguments].
// Aucun shell : les programmes externes sont lancés avec fork + execvp et une liste d'arguments.

#include <algorithm>
#include <array>
#include <cerrno>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <optional>
#include <random>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <fcntl.h>
#include <pwd.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <termios.h>
#include <unistd.h>

#include "clitr.h"  // messages en anglais : T("…"), dictionnaire /usr/share/nebula/i18n/cli-en.json

namespace fs = std::filesystem;
using Args = std::vector<std::string>;

namespace {

// ───────────────────────────────────────────────────────────── utilitaires

struct Exit {
    int code;
};
std::string g_name = "nebula-cli";  // nom de la commande, pour les messages

[[noreturn]] void die(const std::string& msg, int code = 1) {
    std::fprintf(stderr, "%s : %s\n", g_name.c_str(), msg.c_str());
    throw Exit{code};
}

std::string env(const char* name) {
    const char* v = std::getenv(name);
    return v ? v : "";
}
std::string homeDir() {
    std::string h = env("HOME");
    if (h.empty())
        if (const passwd* pw = ::getpwuid(::getuid()); pw && pw->pw_dir) h = pw->pw_dir;
    return h;
}
std::string lower(std::string s) {
    for (char& c : s)
        if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a');
    return s;
}
bool startsWith(std::string_view s, std::string_view p) { return s.substr(0, p.size()) == p; }
bool endsWith(std::string_view s, std::string_view p) { return s.size() >= p.size() && s.substr(s.size() - p.size()) == p; }
bool isUrl(std::string_view s) { return startsWith(s, "http://") || startsWith(s, "https://"); }
bool allOf(std::string_view s, bool (*ok)(char), size_t min = 1, size_t max = SIZE_MAX) {
    return s.size() >= min && s.size() <= max && std::all_of(s.begin(), s.end(), ok);
}
bool isDigit(char c) { return c >= '0' && c <= '9'; }
bool isHex(char c) { return isDigit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'); }
bool isSafeName(char c) { return isDigit(c) || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '.' || c == '_' || c == '-'; }
std::string basename(const std::string& p) {
    const auto i = p.find_last_of('/');
    return i == std::string::npos ? p : p.substr(i + 1);
}
// découpe UTF-8 : un élément par caractère (pas par octet)
std::vector<std::string> utf8Chars(const std::string& s) {
    std::vector<std::string> out;
    for (unsigned char c : s) {
        if ((c & 0xC0) == 0x80 && !out.empty()) out.back() += char(c);
        else out.emplace_back(1, char(c));
    }
    return out;
}
std::vector<std::string> splitLines(const std::string& s) {
    std::vector<std::string> out;
    size_t start = 0;
    while (start < s.size()) {
        const size_t end = s.find('\n', start);
        out.push_back(s.substr(start, end == std::string::npos ? std::string::npos : end - start));
        if (end == std::string::npos) break;
        start = end + 1;
    }
    return out;
}
void chopNewlines(std::string& s) {
    while (!s.empty() && (s.back() == '\n' || s.back() == '\r')) s.pop_back();
}

// Distribution de la famille Arch (CachyOS, EndeavourOS…) ? Lu dans /etc/os-release (ID, ID_LIKE).
// Lecture POSIX directe, sans std::getline : nebula-cli reste petit (budget de taille en CI).
bool archBase() {
    static const bool arch = [] {
        char buf[4096];
        const int fd = ::open("/etc/os-release", O_RDONLY | O_CLOEXEC);
        if (fd < 0) return false;
        const ssize_t n = ::read(fd, buf, sizeof buf - 1);
        ::close(fd);
        if (n <= 0) return false;
        buf[n] = '\0';
        for (char* line = buf; line && *line;) {
            char* next = std::strchr(line, '\n');
            if (next) *next++ = '\0';
            const char* v = !std::strncmp(line, "ID=", 3) ? line + 3 : !std::strncmp(line, "ID_LIKE=", 8) ? line + 8 : nullptr;
            if (v) {  // valeur « arch », « "arch" » ou liste « "arch debian" » : mot entier
                for (const char* w = v; (w = std::strstr(w, "arch")); w += 4) {
                    const bool start = w == v || w[-1] == '"' || w[-1] == ' ';
                    const bool stop = w[4] == '\0' || w[4] == '"' || w[4] == ' ';
                    if (start && stop) return true;
                }
            }
            line = next;
        }
        return false;
    }();
    return arch;
}

// commande disponible dans le PATH ?
bool has(const std::string& cmd) {
    if (cmd.find('/') != std::string::npos) return ::access(cmd.c_str(), X_OK) == 0;
    std::string path = env("PATH");
    if (path.empty()) path = "/usr/local/bin:/usr/bin:/bin";
    size_t start = 0;
    for (;;) {
        const size_t end = path.find(':', start);
        std::string dir = path.substr(start, end == std::string::npos ? std::string::npos : end - start);
        if (dir.empty()) dir = ".";
        const std::string p = dir + '/' + cmd;
        struct stat st {};
        if (::stat(p.c_str(), &st) == 0 && S_ISREG(st.st_mode) && ::access(p.c_str(), X_OK) == 0) return true;
        if (end == std::string::npos) return false;
        start = end + 1;
    }
}

std::pair<int, int> termSize() {  // colonnes, lignes
    winsize ws{};
    for (int fd : {1, 2, 0})
        if (::ioctl(fd, TIOCGWINSZ, &ws) == 0 && ws.ws_col > 0) return {ws.ws_col, ws.ws_row > 0 ? ws.ws_row : 24};
    const int c = std::atoi(env("COLUMNS").c_str()), l = std::atoi(env("LINES").c_str());
    return {c > 0 ? c : 80, l > 0 ? l : 24};
}

// ── programmes externes (fork + execvp, jamais de shell)
struct RunOpt {
    bool quietOut = false, quietErr = false;
    const std::string* input = nullptr;  // envoyé sur l'entrée standard
    std::string* output = nullptr;       // sortie standard capturée
};

void writeAll(int fd, const std::string& data) {
    for (size_t done = 0; done < data.size();) {
        const ssize_t n = ::write(fd, data.data() + done, data.size() - done);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) return;
        done += size_t(n);
    }
}

// code de sortie ; 127 = introuvable ; 128 + signal (130 = Ctrl+C)
int run(const Args& argv, const RunOpt& o = {}) {
    if (argv.empty()) return 127;
    int in[2] = {-1, -1}, out[2] = {-1, -1};
    if (o.input && ::pipe2(in, O_CLOEXEC) != 0) return 127;
    if (o.output && ::pipe2(out, O_CLOEXEC) != 0) return 127;
    std::vector<char*> cargv;
    for (const std::string& a : argv) cargv.push_back(const_cast<char*>(a.c_str()));
    cargv.push_back(nullptr);
    std::fflush(stdout);
    std::fflush(stderr);
    const pid_t pid = ::fork();
    if (pid < 0) return 127;
    if (pid == 0) {
        const int null = (o.quietOut || o.quietErr) ? ::open("/dev/null", O_WRONLY) : -1;
        if (o.input) ::dup2(in[0], 0);
        if (o.output) ::dup2(out[1], 1);
        else if (o.quietOut) ::dup2(null, 1);
        if (o.quietErr) ::dup2(null, 2);
        ::execvp(cargv[0], cargv.data());
        ::_exit(127);
    }
    // Ctrl+C est pour le programme lancé (chafa, timg…) : on attend qu'il ait rendu le terminal
    struct sigaction ign {}, oldInt {}, oldQuit {}, oldPipe {};
    ign.sa_handler = SIG_IGN;
    sigemptyset(&ign.sa_mask);
    ::sigaction(SIGINT, &ign, &oldInt);
    ::sigaction(SIGQUIT, &ign, &oldQuit);
    ::sigaction(SIGPIPE, &ign, &oldPipe);
    if (o.input) {
        ::close(in[0]);
        writeAll(in[1], *o.input);
        ::close(in[1]);
    }
    if (o.output) {
        ::close(out[1]);
        char buf[65536];
        for (;;) {
            const ssize_t n = ::read(out[0], buf, sizeof buf);
            if (n < 0 && errno == EINTR) continue;
            if (n <= 0) break;
            o.output->append(buf, size_t(n));
        }
        ::close(out[0]);
    }
    int status = 0;
    while (::waitpid(pid, &status, 0) < 0 && errno == EINTR) {
    }
    ::sigaction(SIGINT, &oldInt, nullptr);
    ::sigaction(SIGQUIT, &oldQuit, nullptr);
    ::sigaction(SIGPIPE, &oldPipe, nullptr);
    if (WIFEXITED(status)) return WEXITSTATUS(status);
    if (WIFSIGNALED(status)) return 128 + WTERMSIG(status);
    return 1;
}
// arrêt demandé (Ctrl+C) pendant un programme lancé : on s'arrête aussi
int runOrStop(const Args& argv, const RunOpt& o = {}) {
    const int code = run(argv, o);
    if (code == 128 + SIGINT) throw Exit{130};
    return code;
}
std::string capture(const Args& argv, int* code = nullptr) {
    std::string out;
    RunOpt o;
    o.output = &out;
    o.quietErr = true;
    const int c = runOrStop(argv, o);
    if (code) *code = c;
    chopNewlines(out);
    return out;
}
// lancé en arrière-plan, détaché du terminal (comme « commande & »)
void spawnDetached(const Args& argv) {
    std::vector<char*> cargv;
    for (const std::string& a : argv) cargv.push_back(const_cast<char*>(a.c_str()));
    cargv.push_back(nullptr);
    const pid_t pid = ::fork();
    if (pid == 0) {
        ::setsid();
        if (::fork() == 0) {
            ::execvp(cargv[0], cargv.data());
            ::_exit(127);
        }
        ::_exit(0);
    }
    if (pid > 0) ::waitpid(pid, nullptr, 0);
}

// dossier temporaire supprimé à la fin, même après Ctrl+C ou une erreur
struct TmpDir {
    std::string path;
    TmpDir() = default;
    TmpDir(const TmpDir&) = delete;
    TmpDir& operator=(const TmpDir&) = delete;
    ~TmpDir() {
        std::error_code ec;
        if (!path.empty()) fs::remove_all(path, ec);
    }
    const std::string& get() {
        if (path.empty()) {
            std::string base = env("TMPDIR");
            if (base.empty()) base = "/tmp";
            std::string t = base + "/nebula-XXXXXX";
            if (!::mkdtemp(t.data())) die(T("dossier temporaire impossible"));
            path = t;
        }
        return path;
    }
};

// téléchargement http(s) uniquement, taille et durée limitées
bool download(const std::string& url, const std::string& dest, long maxBytes, int maxSeconds) {
    RunOpt o;
    o.quietErr = true;
    return runOrStop({"curl", "-fsSL", "--proto", "=https,http", "--max-filesize", std::to_string(maxBytes), "--max-time",
                      std::to_string(maxSeconds), "-o", dest, "--", url},
                     o) == 0;
}

// options courtes façon getopts : « spec » = lettres, « : » après celles qui prennent une valeur
struct Opt {
    char c;
    std::string val;
};
bool getopts(Args& args, std::string_view spec, std::vector<Opt>& out) {
    size_t i = 0;
    for (; i < args.size(); ++i) {
        const std::string& a = args[i];
        if (a == "--") {
            ++i;
            break;
        }
        if (a.size() < 2 || a[0] != '-') break;
        for (size_t j = 1; j < a.size(); ++j) {
            const char c = a[j];
            const size_t pos = spec.find(c);
            if (c == ':' || pos == std::string_view::npos) return false;
            if (pos + 1 < spec.size() && spec[pos + 1] == ':') {
                std::string val = a.substr(j + 1);
                if (val.empty()) {
                    if (i + 1 >= args.size()) return false;
                    val = args[++i];
                }
                out.push_back({c, val});
                break;
            }
            out.push_back({c, {}});
        }
    }
    args.erase(args.begin(), args.begin() + long(std::min(i, args.size())));
    return true;
}

int parseWidth(const std::string& v) {  // 1 à 4 chiffres, > 0
    if (!allOf(v, isDigit, 1, 4) || std::stoi(v) <= 0) die(T("largeur invalide : ") + v, 2);
    return std::stoi(v);
}

// couleurs Nébula
constexpr const char* kViolet = "\033[38;2;167;139;250m";
constexpr const char* kCyan = "\033[38;2;34;211;238m";
constexpr const char* kGray = "\033[38;2;140;145;175m";
constexpr const char* kOk = "\033[38;2;52;211;153m";
constexpr const char* kKo = "\033[38;2;248;113;113m";
constexpr const char* kYellow = "\033[38;2;251;191;36m";
constexpr const char* kReset = "\033[0m";
constexpr const char* kBold = "\033[1m";

std::string dot(const std::string& cmd) { return std::string(has(cmd) ? kOk : kKo) + (has(cmd) ? "●" : "○") + kReset; }

// ───────────────────────────────────────────────────────────── img / gif

bool imageExtension(const std::string& f) {
    static const char* exts[] = {".png", ".jpg", ".jpeg", ".gif", ".webp", ".bmp", ".tif",
                                 ".tiff", ".svg", ".avif", ".heic", ".ico", ".xpm"};
    const std::string l = lower(f);
    return std::any_of(std::begin(exts), std::end(exts), [&](const char* e) { return endsWith(l, e); });
}

int img(Args args, bool gif) {
    g_name = gif ? "gif" : "img";
    const std::string& n = g_name;
    auto usage = [&](FILE* f) {
        std::fprintf(f,
                     T("%1$s — afficher des images dans le terminal\n\n"
                     "  %1$s photo.jpg                   une image\n"
                     "  %1$s *.png                       plusieurs images, avec leur nom\n"
                     "  %1$s ~/Images                    tout un dossier (galerie)\n"
                     "  %1$s https://exemple.fr/a.png    une image du web (rien n'est gardé)\n"
                     "  %1$s -l 40 photo.jpg             largeur maximale : 40 colonnes\n"
                     "  %1$s -t photo.jpg                mode texte (caractères colorés, marche partout)\n\n"
                     "  gif anim.gif                      GIF animé (Ctrl+C pour arrêter)\n\n"
                     "Voir aussi : vid, qrc, fond, palette, titre, terminal-aide\n"),
                     n.c_str());
    };
    if (!has("chafa")) die(archBase() ? T("chafa est absent (sudo pacman -S chafa)") : T("chafa est absent (sudo apt install chafa)"));
    std::vector<Opt> opts;
    if (!getopts(args, "l:th", opts)) {
        usage(stderr);
        return 2;
    }
    int width = 0;
    bool text = false;
    for (const Opt& o : opts) {
        if (o.c == 'l') width = parseWidth(o.val);
        else if (o.c == 't') text = true;
        else {
            usage(stdout);
            return 0;
        }
    }
    if (args.empty()) {
        usage(stdout);
        return 0;
    }
    const auto [cols, lines] = termSize();
    const bool fullWidth = width == 0 || width == cols;
    if (width == 0) width = cols;
    int height = lines > 6 ? lines - 2 : lines;

    Args files;
    for (const std::string& a : args) {
        std::error_code ec;
        if (isUrl(a)) {
            files.push_back(a);
        } else if (fs::is_directory(a, ec)) {
            Args found;
            for (const fs::directory_entry& e : fs::directory_iterator(a, ec))
                if (e.is_regular_file(ec) && !e.is_symlink(ec) && imageExtension(e.path().filename().string()))
                    found.push_back((fs::path(a) / e.path().filename()).string());
            std::sort(found.begin(), found.end());
            files.insert(files.end(), found.begin(), found.end());
        } else if (fs::is_regular_file(a, ec)) {
            files.push_back(a);
        } else {
            std::fprintf(stderr, T("%s : introuvable : %s\n"), n.c_str(), a.c_str());
        }
    }
    if (files.empty()) die(T("aucune image à afficher"));
    // Galerie : plusieurs images → plus petites, pour en voir plusieurs à la fois
    if (files.size() > 1 && fullWidth) {
        width = cols / 2;
        height /= 2;
    }
    Args chafa{"chafa", "--size", std::to_string(width) + "x" + std::to_string(height)};
    if (text) chafa.insert(chafa.end(), {"-f", "symbols"});
    else if (!env("KONSOLE_VERSION").empty()) chafa.insert(chafa.end(), {"-f", "sixels"});  // Konsole : pleine qualité
    if (!gif) chafa.insert(chafa.end(), {"--animate", "off"});

    TmpDir tmp;
    int status = 0, count = 0;
    for (const std::string& f : files) {
        const std::string title = files.size() > 1 ? basename(f) : std::string();
        std::string local = f;
        if (isUrl(f)) {
            local = tmp.get() + "/image-" + std::to_string(++count);
            if (!download(f, local, 52428800, 60)) {
                std::fprintf(stderr, T("%s : téléchargement impossible : %s\n"), n.c_str(), f.c_str());
                status = 1;
                continue;
            }
        }
        if (!title.empty()) std::printf("\033[1;38;2;167;139;250m%s\033[0m\n", title.c_str());
        Args argv = chafa;
        argv.insert(argv.end(), {"--", local});
        if (runOrStop(argv) != 0) {
            std::fprintf(stderr, "%s : format non reconnu : %s\n", n.c_str(), (title.empty() ? f : title).c_str());
            status = 1;
        }
    }
    return status;
}

// ───────────────────────────────────────────────────────────── vid

int vid(Args args) {
    g_name = "vid";
    auto usage = [](FILE* f) {
        std::fputs(T("vid — lire une vidéo dans le terminal (sans le son)\n\n"
                   "  vid film.mp4                       lecture\n"
                   "  vid -b anim.webm                   en boucle (Ctrl+C pour arrêter)\n"
                   "  vid -l 60 film.mkv                 largeur maximale : 60 colonnes\n"
                   "  vid -t film.mp4                    mode texte (marche dans tous les terminaux)\n"
                   "  vid https://exemple.fr/clip.mp4    une vidéo du web (200 Mo max, rien n'est gardé)\n\n"
                   "Voir aussi : img, gif, qrc, fond, palette, titre, terminal-aide\n"),
                   f);
    };
    if (!has("timg")) die(archBase() ? T("timg est absent (sudo pacman -S timg)") : T("timg est absent (sudo apt install timg)"));
    std::vector<Opt> opts;
    if (!getopts(args, "bl:th", opts)) {
        usage(stderr);
        return 2;
    }
    bool loop = false, text = false;
    int width = 0;
    for (const Opt& o : opts) {
        if (o.c == 'b') loop = true;
        else if (o.c == 'l') width = parseWidth(o.val);
        else if (o.c == 't') text = true;
        else {
            usage(stdout);
            return 0;
        }
    }
    if (args.size() != 1) {
        usage(stdout);
        return 0;
    }
    std::string src = args[0];
    TmpDir tmp;
    if (isUrl(src)) {
        std::printf(T("Téléchargement…\r"));
        std::fflush(stdout);
        const std::string dest = tmp.get() + "/video";
        if (!download(src, dest, 209715200, 300)) die(T("téléchargement impossible : ") + src);
        src = dest;
    }
    std::error_code ec;
    if (!fs::is_regular_file(src, ec)) die(T("introuvable : ") + src);
    const auto [cols, lines] = termSize();
    Args argv{"timg", "-V", "--title", "-g", std::to_string(width ? width : cols) + "x" + std::to_string(lines > 4 ? lines - 2 : lines)};
    if (loop) argv.push_back("--loops=-1");
    // sinon timg interroge le terminal et choisit le meilleur mode (kitty, sixels, iTerm2 ou blocs)
    if (text) argv.push_back("-pq");  // quarts de blocs colorés
    argv.insert(argv.end(), {"--", src});
    return runOrStop(argv);  // (le fichier temporaire est supprimé après la lecture)
}

// ───────────────────────────────────────────────────────────── qrc

termios g_tty{};
int g_ttyFd = -1;
void restoreTty(int) {
    if (g_ttyFd >= 0) ::tcsetattr(g_ttyFd, TCSAFLUSH, &g_tty);
    ::_exit(130);
}
// mot de passe lu sur le terminal, sans l'afficher
std::string readSecret(const std::string& prompt) {
    const int fd = ::open("/dev/tty", O_RDWR | O_CLOEXEC);
    if (fd < 0) die(T("pas de terminal pour demander le mot de passe (donnez-le en 3e argument)"));
    std::fputs(prompt.c_str(), stderr);
    std::fflush(stderr);
    const bool isTty = ::tcgetattr(fd, &g_tty) == 0;
    if (isTty) {
        g_ttyFd = fd;
        std::signal(SIGINT, restoreTty);
        std::signal(SIGTERM, restoreTty);
        termios silent = g_tty;
        silent.c_lflag &= ~tcflag_t(ECHO);
        ::tcsetattr(fd, TCSAFLUSH, &silent);
    }
    std::string s;
    char c;
    while (::read(fd, &c, 1) == 1 && c != '\n') s += c;
    if (isTty) {
        ::tcsetattr(fd, TCSAFLUSH, &g_tty);
        g_ttyFd = -1;
        std::signal(SIGINT, SIG_DFL);
        std::signal(SIGTERM, SIG_DFL);
    }
    ::close(fd);
    std::puts("");
    chopNewlines(s);
    return s;
}
// caractères spéciaux du format Wi-Fi : \ ; , : "
std::string wifiEscape(const std::string& s) {
    std::string out;
    for (char c : s) {
        if (c == '\\' || c == ';' || c == ',' || c == ':' || c == '"') out += '\\';
        out += c;
    }
    return out;
}

int qrc(Args args) {
    g_name = "qrc";
    auto usage = [] {
        std::fputs(T("qrc — QR code dans le terminal (à scanner avec un téléphone)\n\n"
                   "  qrc https://exemple.fr              un lien\n"
                   "  qrc \"Bonjour !\"                     un texte\n"
                   "  echo \"texte\" | qrc                  depuis une autre commande\n"
                   "  qrc --wifi \"MaBox\"                  partager le Wi-Fi (le mot de passe est demandé, jamais affiché)\n"
                   "  qrc -o code.png \"texte\"             enregistrer en image PNG\n\n"
                   "Voir aussi : img, gif, vid, fond, palette, titre, terminal-aide\n"),
                   stdout);
    };
    if (!has("qrencode")) die(archBase() ? T("qrencode est absent (sudo pacman -S qrencode)") : T("qrencode est absent (sudo apt install qrencode)"));
    std::string out, text;
    if (!args.empty() && (args[0] == "-h" || args[0] == "--help")) {
        usage();
        return 0;
    }
    if (!args.empty() && args[0] == "-o") {
        if (args.size() < 2) die(T("indiquez le fichier PNG"), 2);
        out = args[1];
        args.erase(args.begin(), args.begin() + 2);
    }
    if (!args.empty() && args[0] == "--wifi") {
        if (args.size() < 2) die(T("indiquez le nom du réseau : qrc --wifi \"MaBox\""), 2);
        const std::string& ssid = args[1];
        const std::string pass = args.size() >= 3 ? args[2] : readSecret(T("Mot de passe du Wi-Fi « ") + ssid + T(" » (vide = réseau ouvert) : "));
        text = pass.empty() ? "WIFI:T:nopass;S:" + wifiEscape(ssid) + ";;"
                            : "WIFI:T:WPA;S:" + wifiEscape(ssid) + ";P:" + wifiEscape(pass) + ";;";
    } else if (!args.empty()) {
        for (size_t i = 0; i < args.size(); ++i) text += (i ? " " : "") + args[i];
    } else if (!::isatty(0)) {
        char buf[4000];
        size_t got = 0;
        while (got < sizeof buf) {
            const ssize_t r = ::read(0, buf + got, sizeof buf - got);
            if (r < 0 && errno == EINTR) continue;
            if (r <= 0) break;
            got += size_t(r);
        }
        text.assign(buf, got);
        while (!text.empty() && text.back() == '\n') text.pop_back();
    } else {
        usage();
        return 0;
    }
    if (text.empty()) die(T("rien à encoder"));
    if (utf8Chars(text).size() > 2900) die(T("texte trop long pour un QR code (2900 caractères maximum)"));
    RunOpt o;
    o.input = &text;
    if (!out.empty()) {
        if (!endsWith(lower(out), ".png")) out += ".png";
        if (runOrStop({"qrencode", "-s", "10", "-m", "2", "-o", out}, o) != 0) return 1;
        std::printf(T("QR code enregistré : %s\n"), out.c_str());
        return 0;
    }
    return runOrStop({"qrencode", "-t", "ANSIUTF8", "-m", "2"}, o);
}

// ───────────────────────────────────────────────────────────── fond

const std::string kWalls = "/usr/share/wallpapers";

Args wallNames() {
    Args names;
    std::error_code ec;
    for (const fs::directory_entry& e : fs::directory_iterator(kWalls, ec)) {
        const std::string n = e.path().filename().string();
        if (!n.empty() && n[0] != '.' && fs::is_directory(e.path() / "contents" / "images", ec)) names.push_back(n);
    }
    std::sort(names.begin(), names.end());
    return names;
}
// le plus grand fichier d'images d'un fond Nébula
std::optional<std::string> nebulaWall(const std::string& name) {
    if (!allOf(name, isSafeName)) return std::nullopt;
    std::error_code ec;
    const fs::path d = fs::path(kWalls) / name / "contents" / "images";
    std::optional<std::string> best;
    std::uintmax_t bestSize = 0;
    for (const fs::directory_entry& e : fs::directory_iterator(d, ec))
        if (e.is_regular_file(ec))
            if (const auto s = e.file_size(ec); !ec && (!best || s > bestSize)) {
                best = e.path().string();
                bestSize = s;
            }
    return best;
}
// vraie image ? (signature du fichier, pas seulement l'extension)
bool isImageFile(const std::string& path) {
    unsigned char b[12] = {};
    std::ifstream f(path, std::ios::binary);
    if (!f.read(reinterpret_cast<char*>(b), sizeof b) && f.gcount() < 2) return false;
    const auto n = f.gcount();
    if (n >= 4 && b[0] == 0x89 && b[1] == 'P' && b[2] == 'N' && b[3] == 'G') return true;  // PNG
    if (n >= 3 && b[0] == 0xFF && b[1] == 0xD8 && b[2] == 0xFF) return true;                // JPEG
    if (b[0] == 'B' && b[1] == 'M') return true;                                              // BMP
    return n >= 12 && std::memcmp(b, "RIFF", 4) == 0 && std::memcmp(b + 8, "WEBP", 4) == 0;   // WebP
}

void applyWallpaper(const std::string& arg) {
    char* real = ::realpath(arg.c_str(), nullptr);
    if (!real) die(T("introuvable : ") + arg);
    const std::string f = real;
    std::free(real);
    if (!isImageFile(f)) die(T("ce n'est pas une image PNG, JPEG, WebP ou BMP : ") + arg);
    // Hyprland (CachyOS Hyprland, Caelestia…) : Caelestia, swww ou hyprpaper
    const char* desk = std::getenv("XDG_CURRENT_DESKTOP");
    if ((desk && std::strstr(desk, "Hyprland")) || std::getenv("HYPRLAND_INSTANCE_SIGNATURE")) {
        RunOpt q;
        q.quietOut = true;
        const int rc = has("caelestia") ? runOrStop({"caelestia", "wallpaper", "-f", f}, q)
                       : has("swww")    ? runOrStop({"swww", "img", f}, q)
                       : has("hyprctl") ? runOrStop({"hyprctl", "hyprpaper", "reload", "," + f}, q)
                                        : -1;
        if (rc == -1) die(T("Hyprland : installez Caelestia, swww ou hyprpaper pour changer le fond d'écran"));
        if (rc != 0) die(T("Hyprland n'a pas accepté cette image"));
        std::printf(T("%s✓%s Fond d'écran : %s\n"), kOk, kReset, basename(f).c_str());
        return;
    }
    if (!has("plasma-apply-wallpaperimage")) die(T("Plasma est introuvable"));
    RunOpt q;
    q.quietOut = true;
    if (runOrStop({"plasma-apply-wallpaperimage", f}, q) != 0) die(T("Plasma n'a pas accepté cette image"));
    if (has("kwriteconfig6"))
        runOrStop({"kwriteconfig6", "--file", "kscreenlockerrc", "--group", "Greeter", "--group", "Wallpaper", "--group",
                   "org.kde.image", "--group", "General", "--key", "Image", "file://" + f});
    std::printf(T("%s✓%s Fond d'écran : %s\n"), kOk, kReset, basename(f).c_str());
}

int selfAs(const std::string& name, const Args& args, bool quietErr);

int fond(Args args) {
    g_name = "fond";
    const std::string a = args.empty() ? "" : args[0];
    if (a.empty() || a == "-h" || a == "--help") {
        std::fputs(T("fond — changer le fond d'écran depuis le terminal\n\n"
                   "  fond photo.jpg                       une image de votre PC\n"
                   "  fond https://exemple.fr/paysage.jpg  une image du web (gardée dans Images/Fonds d'écran)\n"
                   "  fond Lagon                           un fond de Nébula OS\n"
                   "  fond --liste                         les fonds de Nébula OS (avec aperçu : fond --liste -a)\n"
                   "  fond --hasard                        un fond de Nébula OS au hasard\n\n"
                   "Voir aussi : img, gif, vid, qrc, palette, titre, terminal-aide\n"),
                   stdout);
        return 0;
    }
    if (a == "--liste" || a == "-l") {
        const bool preview = args.size() > 1 && args[1] == "-a" && has("chafa");
        for (const std::string& n : wallNames()) {
            std::printf("  %s%s%s\n", kViolet, n.c_str(), kReset);
            if (preview) selfAs("img", {"-l", "40", kWalls + "/" + n + "/contents/screenshot.png"}, true);
        }
        return 0;
    }
    if (a == "--hasard") {
        const Args all = wallNames();
        if (all.empty()) die(T("aucun fond Nébula"));
        std::random_device rd;
        const auto wall = nebulaWall(all[rd() % all.size()]);
        if (!wall) die(T("aucun fond Nébula"));
        applyWallpaper(*wall);
        return 0;
    }
    if (isUrl(a)) {
        std::string pictures = capture({"xdg-user-dir", "PICTURES"});
        if (pictures.empty()) pictures = homeDir() + "/Images";
        const std::string dir = pictures + "/Fonds d'écran";
        std::error_code ec;
        fs::create_directories(dir, ec);
        std::string base = basename(a);
        base = base.substr(0, base.find('?'));
        for (char& c : base)
            if (!isSafeName(c)) c = '_';
        if (base.empty()) base = "fond";
        char stamp[32];
        const std::time_t now = std::time(nullptr);
        std::strftime(stamp, sizeof stamp, "%Y%m%d-%H%M%S", std::localtime(&now));
        const std::string dest = dir + "/" + stamp + "-" + base.substr(0, 60);
        if (!download(a, dest, 52428800, 120)) {
            fs::remove(dest, ec);
            die(T("téléchargement impossible : ") + a);
        }
        if (!isImageFile(dest)) {
            fs::remove(dest, ec);
            die(T("ce lien ne donne pas une image"));
        }
        applyWallpaper(dest);
        return 0;
    }
    std::error_code ec;
    if (fs::is_regular_file(a, ec)) applyWallpaper(a);
    else if (const auto w = nebulaWall(a)) applyWallpaper(*w);
    else die(T("introuvable : ") + a + T(" (fond --liste pour voir les fonds de Nébula)"));
    return 0;
}

// ───────────────────────────────────────────────────────────── palette

std::optional<std::array<int, 3>> parseHex(std::string h) {
    if (!h.empty() && h[0] == '#') h.erase(0, 1);
    if (!allOf(h, isHex, 6, 6)) return std::nullopt;
    const int v = int(std::strtol(h.c_str(), nullptr, 16));
    return std::array<int, 3>{(v >> 16) & 255, (v >> 8) & 255, v & 255};
}

int palette(const Args& args) {
    g_name = "palette";
    if (!args.empty() && (args[0] == "-h" || args[0] == "--help")) {
        std::fputs(T("palette — tester les couleurs du terminal\n\n"
                   "  palette                       16 couleurs, 256 couleurs et dégradé 24 bits\n"
                   "  palette '#8b5cf6' '#22d3ee'   aperçu de couleurs précises (code hexadécimal)\n\n"
                   "Voir aussi : img, gif, vid, qrc, fond, titre, terminal-aide\n"),
                   stdout);
        return 0;
    }
    if (!args.empty()) {
        int status = 0;
        for (const std::string& c : args) {
            const auto rgb = parseHex(c);
            if (!rgb) {
                std::fprintf(stderr, T("palette : couleur invalide : %s\n"), c.c_str());
                status = 1;
                continue;
            }
            const auto [r, g, b] = *rgb;
            const char* fg = r * 299 + g * 587 + b * 114 > 150000 ? "20;20;30" : "255;255;255";
            std::printf("\033[48;2;%d;%d;%dm\033[38;2;%sm   #%02x%02x%02x   \033[0m  rgb(%d, %d, %d)\n", r, g, b, fg, r, g, b, r, g, b);
        }
        return status;
    }
    const int cols = termSize().first;
    std::string o = "\n\033[1m16 couleurs\033[0m\n";
    char buf[64];
    for (int i = 0; i <= 15; ++i) {
        std::snprintf(buf, sizeof buf, "\033[48;5;%dm  %2d  \033[0m", i, i);
        o += buf;
        if (i == 7) o += '\n';
    }
    o += "\n\n\033[1m256 couleurs\033[0m\n";
    for (int row = 0; row <= 5; ++row) {
        for (int col = 0; col <= 35; ++col) {
            std::snprintf(buf, sizeof buf, "\033[48;5;%dm  \033[0m", 16 + row * 36 + col);
            o += buf;
        }
        o += '\n';
    }
    for (int i = 232; i <= 255; ++i) {
        std::snprintf(buf, sizeof buf, "\033[48;5;%dm   \033[0m", i);
        o += buf;
    }
    o += T("\n\n\033[1mDégradé 24 bits (vraies couleurs)\033[0m\n");
    const int w = cols > 100 ? 100 : cols;
    for (int line = 0; line <= 1; ++line) {
        for (int i = 0; i < w; ++i) {
            // arc-en-ciel : teinte de 0 à 360°
            const int h = i * 360 / w;
            const int d = std::abs(h % 120 - 60);
            const int x = (60 - d) * 255 / 60;
            int r, g, b;
            switch (h / 60) {
            case 0: r = 255, g = x, b = 0; break;
            case 1: r = x, g = 255, b = 0; break;
            case 2: r = 0, g = 255, b = x; break;
            case 3: r = 0, g = x, b = 255; break;
            case 4: r = x, g = 0, b = 255; break;
            default: r = 255, g = 0, b = x; break;
            }
            if (line == 1) r /= 2, g /= 2, b /= 2;
            std::snprintf(buf, sizeof buf, "\033[48;2;%d;%d;%dm \033[0m", r, g, b);
            o += buf;
        }
        o += '\n';
    }
    o += T("\n\033[1mStyles\033[0m  \033[1mgras\033[0m  \033[3mitalique\033[0m  \033[4msouligné\033[0m  \033[9mbarré\033[0m  "
         "\033[2mestompé\033[0m  \033[7minversé\033[0m\n\n");
    std::fputs(o.c_str(), stdout);
    return 0;
}

// ───────────────────────────────────────────────────────────── titre

int titre(Args args) {
    g_name = "titre";
    auto usage = [] {
        std::fputs(T("titre — écrire en grand et en couleurs dans le terminal\n\n"
                   "  titre Bonjour                     dégradé Nébula (violet → cyan)\n"
                   "  titre -c '#f97316' '#ec4899' Salut   vos deux couleurs\n"
                   "  titre -p mini Coucou              autre police (standard, big, mini, slant, small…)\n\n"
                   "Voir aussi : img, gif, vid, qrc, fond, palette, terminal-aide\n"),
                   stdout);
    };
    std::array<int, 3> c1{0xa7, 0x8b, 0xfa}, c2{0x22, 0xd3, 0xee};
    std::string font = "standard";
    size_t i = 0;
    while (i < args.size()) {
        const std::string& a = args[i];
        if (a == "-h" || a == "--help") {
            usage();
            return 0;
        }
        if (a == "-c") {
            if (args.size() - i < 3) die("-c attend deux couleurs", 2);
            const auto x = parseHex(args[i + 1]), y = parseHex(args[i + 2]);
            if (!x) die(T("couleur invalide : ") + args[i + 1], 2);
            if (!y) die(T("couleur invalide : ") + args[i + 2], 2);
            c1 = *x;
            c2 = *y;
            i += 3;
        } else if (a == "-p") {
            if (args.size() - i < 2) die(T("-p attend une police"), 2);
            if (!allOf(args[i + 1], [](char c) { return isSafeName(c) && c != '.'; })) die(T("police invalide : ") + args[i + 1], 2);
            font = args[i + 1];
            i += 2;
        } else {
            if (a == "--") ++i;
            break;
        }
    }
    if (i >= args.size()) {
        usage();
        return 0;
    }
    std::string text;
    for (size_t k = i; k < args.size(); ++k) text += (k > i ? " " : "") + args[k];

    std::string art = text;  // sans figlet : le texte en couleurs, simplement
    if (has("figlet")) {
        const std::string cols = std::to_string(termSize().first);
        int code = 0;
        art = capture({"figlet", "-w", cols, "-f", font, "--", text}, &code);
        if (code != 0) art = capture({"figlet", "-w", cols, "--", text});
    }
    const auto lines = splitLines(art);
    std::vector<std::vector<std::string>> chars;
    size_t width = 1;
    for (const std::string& l : lines) {
        chars.push_back(utf8Chars(l));
        width = std::max(width, chars.back().size());
    }
    std::string out;
    char buf[48];
    for (const auto& l : chars) {
        for (size_t k = 0; k < l.size(); ++k) {
            if (l[k] == " ") {
                out += ' ';
                continue;
            }
            const long w = long(width), x = long(k);
            std::snprintf(buf, sizeof buf, "\033[1;38;2;%ld;%ld;%ldm", c1[0] + (c2[0] - c1[0]) * x / w,
                          c1[1] + (c2[1] - c1[1]) * x / w, c1[2] + (c2[2] - c1[2]) * x / w);
            out += buf + l[k];
        }
        out += "\033[0m\n";
    }
    std::fputs(out.c_str(), stdout);
    return 0;
}

// ───────────────────────────────────────────────────────────── terminal-aide

int terminalAide(const Args&) {
    g_name = "terminal-aide";
    if (has("figlet")) titre({"-p", "small", "Nebula OS"});
    else std::printf("\n%s%s✦ Nébula OS%s\n", kViolet, kBold, kReset);
    std::printf(T("%sImages, vidéos et couleurs dans le terminal%s\n\n"), kBold, kReset);
    struct Cmd {
        const char* name;
        const char* needs;
        const char* desc;
        std::vector<const char*> examples;
    };
    const Cmd cmds[] = {
        {"img", "chafa", T("Afficher une image, un dossier entier ou une image du web"),
         {"img photo.jpg", "img ~/Images", T("img https://exemple.fr/image.png"), T("img -l 40 photo.jpg   (plus petit)")}},
        {"gif", "chafa", T("GIF animé (Ctrl+C pour arrêter)"), {"gif chat.gif"}},
        {"vid", "timg", T("Vidéo dans le terminal, sans le son"), {"vid film.mp4", "vid -b boucle.webm   (en boucle)"}},
        {"qrc", "qrencode", T("QR code à scanner avec un téléphone"), {T("qrc https://exemple.fr"), T("qrc --wifi \"MaBox\"   (partager le Wi-Fi)")}},
        {"fond", "plasma-apply-wallpaperimage", T("Changer le fond d'écran"), {"fond photo.jpg", "fond Lagon", "fond --hasard", "fond --liste -a"}},
        {"palette", "palette", T("Tester les couleurs du terminal"), {"palette", "palette '#8b5cf6'"}},
        {"titre", "figlet", T("Écrire en grand, en dégradé"), {T("titre Bonjour"), "titre -c '#f97316' '#ec4899' Salut"}},
        {"fastfetch", "fastfetch", T("Fiche de votre PC avec le logo"), {"fastfetch"}},
        {"osint", "osint", T("Boîte à outils OSINT (usage légal)"), {"osint"}},
    };
    for (const Cmd& c : cmds) {
        std::printf("  %s %s%-9s%s %s\n", dot(c.needs).c_str(), kCyan, c.name, kReset, c.desc);
        for (const char* ex : c.examples) std::printf("      %s%s%s\n", kGray, ex, kReset);
    }
    std::printf(T("\n%sChaque commande a son aide : img -h, vid -h, qrc -h…%s\n"), kGray, kReset);
    if (!env("KONSOLE_VERSION").empty()) {
        std::printf(T("%sKonsole affiche les images en pleine qualité (sixels).%s\n"), kGray, kReset);
        const std::string logo = "/usr/share/icons/hicolor/128x128/apps/nebula-logo.png";
        if (::access(logo.c_str(), R_OK) == 0 && has("chafa")) {
            std::puts("");
            selfAs("img", {"-l", "24", logo}, false);
        }
    }
    std::puts("");
    return 0;
}

// ───────────────────────────────────────────────────────────── osint

int osint(const Args&) {
    g_name = "osint";
    std::string o;
    auto section = [&](const char* title) { o += std::string("\n") + kViolet + title + kReset + "\n"; };
    auto t = [&](const char* name, const char* desc, const char* example = "") {
        char buf[512];
        std::snprintf(buf, sizeof buf, "  %s %s%-14s%s %s\n", dot(name).c_str(), kCyan, name, kReset, desc);
        o += buf;
        if (*example) o += std::string("      ") + kGray + example + kReset + "\n";
    };
    o += std::string("\n") + kViolet + T("✦ Boîte à outils OSINT de Nébula OS") + kReset + "\n";
    o += std::string(kYellow) + T("Usage légal uniquement : informations publiques, ou systèmes que vous avez le droit d'analyser.") + kReset + "\n";

    section(T("Personnes, pseudos et comptes"));
    t("sherlock", T("Cherche un pseudo sur des centaines de sites"), T("sherlock pseudo"));
    t("maigret", T("Comme sherlock, plus complet, avec rapport"), T("maigret pseudo --html"));
    t("holehe", T("Sur quels sites une adresse e-mail est inscrite"), T("holehe adresse@exemple.fr"));
    t("h8mail", T("Recherche d'e-mails dans des fuites de données"), T("h8mail -t adresse@exemple.fr"));
    t("socialscan", T("Disponibilité d'un pseudo / e-mail"), T("socialscan pseudo"));
    t("ghunt", T("Informations publiques d'un compte Google"), T("ghunt email adresse@gmail.com"));
    t("toutatis", T("Informations publiques d'un compte Instagram"), T("toutatis -u pseudo -s SESSIONID"));
    t("ignorant", T("Sites liés à un numéro de téléphone"), "ignorant 33 612345678");
    t("phoneinfoga", T("Analyse d'un numéro de téléphone"), "phoneinfoga scan -n +33612345678");
    t("instaloader", T("Télécharge un profil Instagram public"), T("instaloader profil"));
    t("social-analyzer", T("Profils d'une personne sur 1000+ sites, avec score"), T("social-analyzer --username pseudo --metadata"));
    t("gitfive", T("Informations publiques d'un compte GitHub"), T("gitfive user pseudo"));
    t("crosslinked", T("Noms et e-mails des employés via les moteurs de recherche"),
      T("crosslinked -f '{first}.{last}@exemple.fr' 'Entreprise'"));
    t("masto", T("Comptes et instances Mastodon"), T("masto -u pseudo"));
    t("telepathy", T("Analyse de groupes et canaux Telegram publics"), T("telepathy -t canal"));
    t("xeuledoc", T("Propriétaire d'un document Google public"), T("xeuledoc https://docs.google.com/…"));

    section(T("Domaines, sites et infrastructure"));
    t("theHarvester", T("E-mails, sous-domaines et hôtes d'un domaine"), T("theHarvester -d exemple.fr -b all"));
    t("recon-ng", T("Plateforme de reconnaissance modulaire"), "recon-ng");
    t("amass", T("Cartographie des sous-domaines"), T("amass enum -d exemple.fr"));
    t("subfinder", T("Découverte rapide de sous-domaines"), T("subfinder -d exemple.fr"));
    t("sublist3r", T("Sous-domaines via moteurs de recherche"), T("sublist3r -d exemple.fr"));
    t("dnsrecon", T("Analyse DNS"), T("dnsrecon -d exemple.fr"));
    t("dnstwist", T("Domaines d'hameçonnage ressemblants"), T("dnstwist exemple.fr"));
    t("whois", T("Propriétaire d'un domaine ou d'une IP"), T("whois exemple.fr"));
    t("whatweb", T("Technologies utilisées par un site"), T("whatweb https://exemple.fr"));
    t("waybackpy", T("Anciennes versions d'un site (Wayback Machine)"), T("waybackpy --url exemple.fr --oldest"));
    t("shodan", T("Moteur de recherche d'appareils connectés (clé API)"), "shodan host 1.1.1.1");
    t("censys", T("Recherche de certificats et d'hôtes (clé API)"), T("censys search 'exemple.fr'"));
    t("nmap", T("Scan de ports et services"), T("nmap -sV cible"));
    t("bbot", T("Reconnaissance OSINT automatisée (successeur de SpiderFoot)"), T("bbot -t exemple.fr -p subdomain-enum"));
    t("httpx-pd", T("Sondes HTTP : titres, technologies, codes"), T("subfinder -d exemple.fr | httpx-pd -title -tech-detect"));
    t("dnsx", T("Résolution DNS en masse"), T("subfinder -d exemple.fr | dnsx -a -resp"));
    t("katana", T("Explore un site et liste ses pages"), T("katana -u https://exemple.fr"));
    t("naabu", T("Scan de ports rapide"), T("naabu -host exemple.fr"));
    t("uncover", T("Interroge Shodan, Censys, FOFA… en une fois (clés API)"), T("uncover -q exemple.fr"));
    t("alterx", T("Génère des variantes de sous-domaines"), T("echo exemple.fr | alterx"));
    t("knockpy", T("Sous-domaines (Knock)"), T("knockpy -d exemple.fr --recon"));
    t("gau", T("Toutes les URL connues d'un domaine (archives)"), T("gau exemple.fr"));
    t("waymore", T("URL et réponses archivées (Wayback, Common Crawl, OTX)"), T("waymore -i exemple.fr -mode U"));
    t("wafw00f", T("Détecte le pare-feu applicatif d'un site"), T("wafw00f https://exemple.fr"));
    t("checkdmarc", T("SPF, DMARC et MX d'un domaine"), T("checkdmarc exemple.fr"));
    t("testssl.sh", T("Configuration TLS d'un serveur"), T("testssl.sh exemple.fr"));

    section(T("Fichiers, images et métadonnées"));
    t("exiftool", T("Lit les métadonnées (GPS, appareil, auteur…)"), "exiftool photo.jpg");
    t("mat2", T("Supprime les métadonnées avant de partager"), "mat2 document.pdf");
    t("binwalk", T("Fichiers cachés dans un fichier"), T("binwalk -e fichier"));
    t("steghide", T("Stéganographie (messages cachés dans une image)"), "steghide info image.jpg");
    t("foremost", T("Récupération de fichiers supprimés"), T("foremost -i disque.img"));
    t("tesseract", T("Lit le texte d'une image (OCR, français)"), "tesseract capture.png - -l fra");
    t("zbarimg", T("Décode les QR codes et codes-barres d'une image"), "zbarimg image.png");
    t("mediainfo", T("Métadonnées des vidéos et fichiers audio"), "mediainfo video.mp4");
    t("pdfinfo", T("Métadonnées d'un PDF"), "pdfinfo document.pdf");
    t("vol", T("Analyse de mémoire vive (Volatility 3)"), T("vol -f memoire.raw windows.pslist"));
    t("bulk_extractor", T("E-mails, URL, numéros… extraits d'un disque"), T("bulk_extractor -o sortie disque.img"));
    t("yt-dlp", T("Archive une vidéo publique (preuve)"), "yt-dlp URL");
    t("gallery-dl", T("Archive les images d'une galerie publique"), "gallery-dl URL");

    section(T("Texte, hashes et secrets"));
    t("pywhat", T("Identifie un texte : IP, e-mail, carte, crypto…"), T("pywhat 'texte'"));
    t("nth", T("Identifie le type d'un hash"), "nth --text 5f4dcc3b5aa765d61d8327deb882cf99");
    t("gitleaks", T("Secrets oubliés dans un dépôt Git"), T("gitleaks git ./depot"));
    t("trufflehog", T("Clés et mots de passe exposés (Git, fichiers)"), T("trufflehog git https://github.com/…"));

    section(T("Anonymat"));
    t("torsocks", T("Fait passer une commande par Tor"), "torsocks curl https://check.torproject.org");
    t("proxychains4", T("Chaîne de proxys"), T("proxychains4 commande"));
    t("onionshare", T("Partage de fichiers anonyme via Tor"), T("onionshare-cli fichier"));

    o += std::string("\n") + kViolet + T("Audit de sécurité ") + kYellow + T("(uniquement sur vos systèmes ou avec autorisation écrite)") +
         kReset + "\n";
    t("nikto", T("Scanner de serveur web"));
    t("sqlmap", T("Test d'injection SQL"));
    t("gobuster", T("Recherche de dossiers web"));
    t("ffuf", T("Fuzzing web"));
    t("hashcat", T("Audit de mots de passe (GPU)"));
    t("john", T("Audit de mots de passe"));
    t("nuclei", T("Recherche de vulnérabilités connues"));
    t("hydra", T("Test de mots de passe réseau"));
    t("aircrack-ng", T("Audit Wi-Fi"));
    t("lynis", T("Audit de sécurité de CE système"), "sudo lynis audit system");
    t("rkhunter", T("Détection de rootkits"), "sudo rkhunter --check");

    o += std::string("\n") + kGray +
         T("● installé   ○ absent — Nébula Store → Boîte à outils → « Boîte à outils OSINT » pour tout installer.") + kReset + "\n";
    o += std::string(kGray) + T("Applications graphiques : Nébula Store → catégorie « OSINT & cyber » (Wireshark, Ghidra, ZAP…).") +
         kReset + "\n\n";
    std::fputs(o.c_str(), stdout);
    return 0;
}

// ───────────────────────────────────────────────────────────── nebula-live-setup
// Session live uniquement : place l'icône « Installer Nébula OS » sur le bureau et ouvre
// Nébula Store en guise d'accueil.

int liveSetup(const Args&) {
    g_name = "nebula-live-setup";
    std::error_code ec;
    if (!fs::is_directory("/run/live/medium", ec)) return 0;
    const std::string home = homeDir();
    std::string desktop = capture({"xdg-user-dir", "DESKTOP"});
    if (desktop.empty()) desktop = home + "/Desktop";
    fs::create_directories(desktop, ec);
    for (const char* src : {"/usr/share/applications/install-debian.desktop", "/usr/share/applications/calamares.desktop"}) {
        if (!fs::is_regular_file(src, ec)) continue;
        const fs::path dest = fs::path(desktop) / "installer-nebula-os.desktop";
        if (fs::copy_file(src, dest, fs::copy_options::overwrite_existing, ec))
            fs::permissions(dest, fs::perms::owner_exec | fs::perms::group_exec | fs::perms::others_exec, fs::perm_options::add, ec);
        break;
    }
    const fs::path shown = fs::path(home) / ".config" / "nebula-welcome-shown";
    if (!fs::exists(shown, ec)) {
        fs::create_directories(shown.parent_path(), ec);
        { std::ofstream touch(shown); }
        ::sleep(3);
        spawnDetached({"nebula-store"});
    }
    return 0;
}

// ───────────────────────────────────────────────────────────── commandes

bool known(const std::string& name) {
    static const char* names[] = {"img", "gif", "vid", "qrc", "fond", "palette", "titre", "terminal-aide", "osint", "nebula-live-setup"};
    return std::any_of(std::begin(names), std::end(names), [&](const char* n) { return name == n; });
}

int dispatch(const std::string& name, const Args& args) {
    if (name == "img") return img(args, false);
    if (name == "gif") return img(args, true);
    if (name == "vid") return vid(args);
    if (name == "qrc") return qrc(args);
    if (name == "fond") return fond(args);
    if (name == "palette") return palette(args);
    if (name == "titre") return titre(args);
    if (name == "terminal-aide") return terminalAide(args);
    if (name == "osint") return osint(args);
    if (name == "nebula-live-setup") return liveSetup(args);
    return -1;
}

// une commande appelée depuis une autre (aperçu des fonds, logo de terminal-aide)
int selfAs(const std::string& name, const Args& args, bool quietErr) {
    const std::string saved = g_name;
    int code = 1;
    const int savedErr = quietErr ? ::dup(2) : -1;
    if (quietErr)
        if (const int null = ::open("/dev/null", O_WRONLY | O_CLOEXEC); null >= 0) {
            ::dup2(null, 2);
            ::close(null);
        }
    try {
        code = dispatch(name, args);
    } catch (const Exit& e) {
        code = e.code;
        if (code == 130) throw;
    }
    if (savedErr >= 0) {
        ::dup2(savedErr, 2);
        ::close(savedErr);
    }
    g_name = saved;
    return code;
}

}  // namespace

int main(int argc, char** argv) {
    std::string name = basename(argc > 0 && argv[0] ? argv[0] : "nebula-cli");
    Args args(argv + std::min(argc, 1), argv + argc);
    if (!known(name)) {
        // appel direct : nebula-cli <commande> [arguments]
        if (args.empty()) {
            std::fputs(T("usage : nebula-cli <commande> [arguments]\n"
                       "commandes : img gif vid qrc fond palette titre terminal-aide osint nebula-live-setup\n"),
                       stderr);
            return 2;
        }
        name = args.front();
        args.erase(args.begin());
    }
    try {
        if (!known(name)) {
            std::fprintf(stderr, T("nebula-cli : commande inconnue : %s\n"), name.c_str());
            return 2;
        }
        return dispatch(name, args);
    } catch (const Exit& e) {
        return e.code;
    }
}
