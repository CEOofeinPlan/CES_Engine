#include <unordered_map>
#include <unistd.h>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <type_traits>
#include <functional>
#include <stack>
#include <string>
#include <unordered_set>
#include <algorithm>
#include <set>
#include <thread>
#include <mutex>
#include <atomic>
#include <condition_variable>
#include <queue>
#include <variant>
#include <fstream>
#include <iostream>
#include <regex>
#include <cstring>

#include <unistd.h>
#include <termios.h>
#include <fcntl.h>
#include <climits>
#include <linux/input.h>

#include "miniaudio.h"

using namespace std;

namespace CES {
        class Screen;
        class Audio;
        class ThreadPool;
        /*
        
            Farben
        
        */
        struct Color {
            uint8_t r = 0;
            uint8_t g = 0;
            uint8_t b = 0;
            uint8_t a = 0; // Nicht jedes Terminal kann Transparenz

            Color(uint8_t r = 0, uint8_t g = 0, uint8_t b = 0, uint8_t a = 0) {
                this->r = r;
                this->g = g;
                this->b = b;
                this->a = a;
            }

            Color(array<uint8_t, 3> precolor, uint8_t a = 0) {
                this->r = precolor[0];
                this->g = precolor[1];
                this->b = precolor[2];
                this->a = a;
            }

            uint32_t toInt() const {
                return (uint32_t(r) << 24) | (uint32_t(g) << 16) | (uint32_t(b) << 8 ) | uint32_t(a);
            }

            bool operator==(const Color& c) const {
                return (c.a == a && c.r == r && c.b == b && c.g == g);
            }

            struct ColorHash {
                size_t operator()(const Color& c) const {
                    uint32_t packed =
                        (c.r << 24) |
                        (c.g << 16) |
                        (c.b << 8 ) |
                        (c.a);
                    return hash<uint32_t>()(packed);
                }
            };
        };

        using PreColor = array<uint8_t, 3>;

        constexpr PreColor BLACK                    {0, 0, 0};
        constexpr PreColor Light_RED                {128, 0, 0};
        constexpr PreColor Light_GREEN              {0, 128, 0};
        constexpr PreColor Light_YELLOW              {128, 128, 0};
        constexpr PreColor Light_BLUE               {0, 0, 128};
        constexpr PreColor Light_MAGENTA            {128, 0, 128};
        constexpr PreColor Light_CYAN               {0, 128, 128};
        constexpr PreColor Light_GRAY               {192, 192, 192};

        constexpr PreColor GRAY                     {128, 128, 128};
        constexpr PreColor RED                      {255, 0, 0};
        constexpr PreColor GREEN                    {0, 255, 0};
        constexpr PreColor YELLOW                   {255, 255, 0};
        constexpr PreColor BLUE                     {0, 0, 255};
        constexpr PreColor MAGENTA                  {255, 0, 255};
        constexpr PreColor CYAN                     {0, 255, 255};
        constexpr PreColor WHITE                    {255, 255, 255};


        /*
        
            Einzelne Zellen
        
        */
        struct Cell {
            int x, y, z;
            Color ARGB;
            Color Back_ARGB;
            char32_t c;
            
            Cell(int x = 0, int y = 0, int z = 0, Color argb = {}, Color back_argb = {}, char32_t c = {}) {
                this->x = x;
                this->y = y;
                this->z = z;
                this->ARGB = argb;
                this->Back_ARGB = back_argb;
                this->c = c;
            }
            Cell(const Cell& o) {
                x = o.x;
                y = o.y;
                z = o.z;
                c = o.c;
                ARGB = o.ARGB;
                Back_ARGB = o.Back_ARGB;
            }
            Cell& operator=(const Cell& o) {
                this->ARGB = o.ARGB;
                this->Back_ARGB = o.Back_ARGB;
                this->c = o.c;
                this->x = o.x;
                this->y = o.y;
                this->z = o.z;
                return *this;
            }
            bool operator==(const Cell& o) const {
                return (x == o.x && y == o.y && z == o.z && ARGB == o.ARGB && Back_ARGB == o.Back_ARGB && c == o.c);
            }

            struct Cell_Hash {
                size_t operator()(const Cell& v) const noexcept {
                    size_t h = 0;
                    auto mix = [&h](size_t x) { h ^= x + 0x9e3779b97f4a7c15ULL + (h << 6) + (h >> 2); };
                    mix(static_cast<size_t>(v.x));
                    mix(static_cast<size_t>(v.y));
                    mix(static_cast<size_t>(v.z));
                    mix(static_cast<size_t>(v.ARGB.toInt()));
                    mix(static_cast<size_t>(v.Back_ARGB.toInt()));
                    mix(static_cast<size_t>(v.c));
                    return h;
                }
            };

            struct PairHash {
                size_t operator()(const pair<int, int>& p) const noexcept {
                    return (static_cast<size_t>(p.first) << 16) | p.second;
                }
            };

            struct VecHash {
                size_t operator()(const vector<Cell>& v) const noexcept {
                    size_t h = 0;
                    Cell_Hash hasher;

                    for (const auto& p : v) {
                        h ^= hasher(p)
                        + 0x9e3779b97f4a7c15ULL
                        + (h << 6)
                        + (h >> 2);
                    }
                    return h;
                }
            };

            struct VecPtrHash
            {
                size_t operator()(const vector<Cell>* v) const noexcept
                {
                    return hash<const void*>{}(v);
                }
            };

            string convertCHAR32toCHAR(char32_t c) const {
                string out;

                if (c <= 0x7F) {
                    out.push_back(static_cast<char>(c));
                }
                else if (c <= 0x7FF) {
                    out.push_back(static_cast<char>(0xC0 | ((c >> 6) & 0x1F)));
                    out.push_back(static_cast<char>(0x80 | (c & 0x3F)));
                }
                else if (c <= 0xFFFF) {
                    out.push_back(static_cast<char>(0xE0 | ((c >> 12) & 0x0F)));
                    out.push_back(static_cast<char>(0x80 | ((c >> 6) & 0x3F)));
                    out.push_back(static_cast<char>(0x80 | (c & 0x3F)));
                }
                else if (c <= 0x10FFFF) {
                    out.push_back(static_cast<char>(0xF0 | ((c >> 18) & 0x07)));
                    out.push_back(static_cast<char>(0x80 | ((c >> 12) & 0x3F)));
                    out.push_back(static_cast<char>(0x80 | ((c >> 6) & 0x3F)));
                    out.push_back(static_cast<char>(0x80 | (c & 0x3F)));
                }
                else {
                    out = "\xEF\xBF\xBD";
                }

                return out;
            }
        };

        /*
        
            ThreadPool Klasse
        
        */
        class ThreadPool {
            private:
                using Task = function<void()>;
                using PersistentTask = function<void(atomic_bool&)>;

                /* One-time worker pool */
                vector<thread> workers;
                queue<Task> task_queue;
                mutex queue_mtx;
                condition_variable cv;
                atomic_bool stop{false};

                /* Persistent workers */
                struct PersistentWorker {
                    unique_ptr<atomic_bool> flag;
                    thread worker_thread;
                };
                vector<PersistentWorker> persistent_workers;
                mutex persistent_mtx;

                /* Idempotency guard for shutdown() */
                atomic_bool shutdown_done{false};
                mutex shutdown_mtx;

            public:
                explicit ThreadPool(size_t thread_count) {
                    workers.reserve(thread_count);
                    for (size_t i = 0; i < thread_count; ++i) {
                        workers.emplace_back([this] {
                            worker_loop();
                        });
                    }
                }

                /* ThreadPool cannot be copied or moved */
                ThreadPool(const ThreadPool&) = delete;
                ThreadPool& operator=(const ThreadPool&) = delete;

                ~ThreadPool() {
                    shutdown();
                }

                /* Works once, not persistent */
                void enqueue(Task task) {
                    {
                        lock_guard<mutex> lock(queue_mtx);
                        if (stop.load(memory_order_acquire)) {
                            return;
                        }
                        task_queue.push(move(task));
                    }
                    cv.notify_one();
                }

                /* Persistent task with clean stop signal */
                void start_persistent(PersistentTask task) {
                    auto flag = make_unique<atomic_bool>(true);
                    atomic_bool* flag_ptr = flag.get();

                    lock_guard<mutex> lock(persistent_mtx);
                    if (stop.load(memory_order_acquire)) {
                        return;
                    }

                    PersistentWorker entry;
                    entry.flag = move(flag);
                    entry.worker_thread = thread([task = move(task), flag_ptr] {
                        try {
                            while (flag_ptr->load(memory_order_acquire)) {
                                task(*flag_ptr);
                                if (!flag_ptr->load(memory_order_acquire)) {
                                    break;
                                }
                                this_thread::yield();
                            }
                        } catch (...) {
                            /* thread must not destroy the pool */
                        }
                    });

                    persistent_workers.push_back(move(entry));
                }

                void shutdown() {
                    if (shutdown_done.load(memory_order_acquire)) {
                        return;
                    }

                    lock_guard<mutex> shutdown_lock(shutdown_mtx);
                    if (shutdown_done.exchange(true, memory_order_acq_rel)) {
                        return;
                    }

                    /* 1. Stop accepting new tasks and wake one-time workers */
                    {
                        lock_guard<mutex> lock(queue_mtx);
                        stop.store(true, memory_order_release);
                    }
                    cv.notify_all();

                    /* 2. Signal persistent workers first (reduces shutdown latency) */
                    vector<PersistentWorker> local_persistent;
                    {
                        lock_guard<mutex> lock(persistent_mtx);
                        for (auto& entry : persistent_workers) {
                            if (entry.flag) {
                                entry.flag->store(false, memory_order_release);
                            }
                        }
                        local_persistent.swap(persistent_workers);
                    }

                    /* 3. Join one-time workers */
                    for (auto& t : workers) {
                        if (t.joinable()) {
                            t.join();
                        }
                    }

                    /* 4. Join persistent workers */
                    for (auto& entry : local_persistent) {
                        if (entry.worker_thread.joinable()) {
                            entry.worker_thread.join();
                        }
                    }
                }

            private:
                void worker_loop() {
                    while (true) {
                        Task task;

                        {
                            unique_lock<mutex> lock(queue_mtx);
                            cv.wait(lock, [this] {
                                return stop.load(memory_order_acquire) || !task_queue.empty();
                            });

                            if (stop.load(memory_order_acquire) && task_queue.empty()) {
                                return;
                            }

                            task = move(task_queue.front());
                            task_queue.pop();
                        }

                        try {
                            task();
                        } catch (...) {
                            /* thread must not destroy the pool */
                        }
                    }
                }
        };

        /*
        
            Bild Ausgabe
        
        */
        class Screen {
            public:
                Screen() {
                    ClearConsole();
                    ios::sync_with_stdio(false);
                    cin.tie(nullptr);
                    cout << "\033[?1000l\033[?1002l\033[?1049h";
                    cout.flush();
                    last_terminal_sizes = WidthHeight();
                }

                ~Screen() {
                    cout << "\033[?1049l\033[2J\033[1;1H\033[0m\033[?25h";
                    cout.flush();
                }

                void writeText(int x, int y, int z, CES::Color color, CES::Color bg_color, const vector<char32_t>& txt, bool horizontal = true, bool inversive = false) {
                    lock_guard<mutex> lock(mtx_write);
                    for (auto& c : txt) {
                        Cell xy(x, y, z, color, bg_color, c);
                        change.push_back(xy);
                        if (horizontal) x += inversive ? -1 : 1; // Umgedreht schreiben
                        else y += inversive ? -1 : 1;
                    }
                }

                void writeText(int x, int y, int z, CES::Color color, CES::Color bg_color, const string& txt, bool horizontal = true, bool inversive = false) {
                    lock_guard<mutex> lock(mtx_write);
                    for (auto& c : txt) {
                        Cell xy(x,y,z,color,bg_color,c);
                        change.push_back(xy);
                        if (horizontal) x += inversive ? -1 : 1;
                        else y += inversive ? -1 : 1;
                    }
                }

                void writeCell(const Cell& xy) {
                    lock_guard<mutex> lock(mtx_write);
                    change.push_back(xy);
                }

                void writeCell(int x, int y, int z, Color fg, Color bg, char32_t c) {
                    lock_guard<mutex> lock(mtx_write);
                    change.emplace_back(x, y, z, fg, bg, c);
                }

                void writeCell(const vector<Cell>* xy) {
                    if (!xy || xy->empty()) return;
                    lock_guard<mutex> lock(mtx_write);
                    change.insert(change.end(), xy->begin(), xy->end());
                }

                void writeCell(vector<Cell>&& xy) {
                    if (xy.empty()) return;
                    lock_guard<mutex> lock(mtx_write);
                    change.insert(change.end(),
                    make_move_iterator(xy.begin()),
                    make_move_iterator(xy.end()));
                }

                void removeCell(int x, int y) {
                    lock_guard<mutex> lock(mtx_write);
                    erase_frame[{x, y}] = Cell{x, y, INT_MIN, Color(0, 0, 0), Color(0, 0, 0), U' '};
                }

                void removeCell(const Cell& xy) {
                    lock_guard<mutex> lock(mtx_write);
                    erase_frame[{xy.x, xy.y}] = Cell{xy.x, xy.y, INT_MIN, Color(0, 0, 0), Color(0, 0, 0), U' '};
                }

                void removeCell(const vector<Cell>* xy) {
                    if (!xy) return;
                    lock_guard<mutex> lock(mtx_write);
                    for (const auto& c : *xy) erase_frame[{c.x, c.y}] = Cell{c.x, c.y, INT_MIN, Color(0, 0, 0), Color(0, 0, 0), U' '};
                }

                pair<int, int> WidthHeight() const {
                    struct winsize w{};
                    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &w) == 0) return {static_cast<int>(w.ws_col), static_cast<int>(w.ws_row)};
                    return {0, 0};
                }

                void ClearConsole() {
                    cout << "\033[2J\033[3J\033[H" << flush;
                }

                void OutputCurWindow() {
                    const auto [w, h] = WidthHeight();
                    if (w <= 0 || h <= 0) return;

                    const bool size_changed =
                        (w != last_terminal_sizes.first || h != last_terminal_sizes.second);

                    vector<Cell> local_change;
                    unordered_map<pair<int, int>, Cell, Cell::PairHash> local_erase;
                    unordered_map<pair<int, int>, Cell, Cell::PairHash> frame_snapshot;

                    {
                        lock_guard<mutex> lock(mtx_write);
                        local_change.swap(change);
                        local_erase.swap(erase_frame);

                        if (size_changed) {
                            local_change.reserve(local_change.size() + frame.size());
                            for (const auto& [pos, cell] : frame) {
                                local_change.push_back(cell);
                            }
                            frame_snapshot.clear();
                        } else {
                            frame_snapshot = frame;
                        }

                        last_terminal_sizes = {w, h};
                    }

                    if (local_change.empty() && local_erase.empty() && !size_changed) {
                        return;
                    }

                    sort(local_change.begin(), local_change.end(), [](const Cell& a, const Cell& b) {
                        return a.z < b.z;
                    });

                    struct Tile { int x0, y0, x1, y1; };
                    const Tile tiles[4] = {
                        {0,     0,     w / 2, h / 2},
                        {w / 2, 0,     w,     h / 2},
                        {w / 2, h / 2, w,     h},
                        {0,     h / 2, w / 2, h}
                    };

                    static ThreadPool pool(4);
                    string tileBuf[4];
                    vector<pair<pair<int, int>, Cell>> updated[4];
                    atomic<int> remaining{4};

                    for (int th = 0; th < 4; ++th) {
                        pool.enqueue([this, th, b = tiles[th], size_changed, &local_change, &local_erase, &frame_snapshot, &tileBuf, &updated, &remaining]() {
                            auto& out = tileBuf[th];
                            auto& upd = updated[th];
                            out.reserve(4096);

                            for (const auto& [p, _] : local_erase) {
                                if (p.first < b.x0 || p.first >= b.x1 || p.second < b.y0 || p.second >= b.y1) continue;
                                Cell blank{p.first, p.second, INT_MIN, Color(0, 0, 0), Color(0, 0, 0), U' '};
                                upd.emplace_back(p, blank);
                            }

                            for (const Cell& c : local_change) {
                                if (c.x < b.x0 || c.x >= b.x1 || c.y < b.y0 || c.y >= b.y1) continue;
                                if (!size_changed) {
                                    auto it = frame_snapshot.find({c.x, c.y});
                                    if (it != frame_snapshot.end() && it->second.z > c.z) continue;
                                }
                                upd.emplace_back(make_pair(c.x, c.y), c);
                            }

                            auto isTransparentBg = [](const Color& bg) -> bool {
                                return bg.r == 0 && bg.g == 0 && bg.b == 0;
                            };

                            int prev_x = -2, prev_y = -2;
                            int prev_fg = -1, prev_bg = -1;
                            bool prev_bg_set = false;

                            for (const auto& [p, c] : upd) {
                                if (!(p.second == prev_y && p.first == prev_x + 1)) out += "\033[" + to_string(c.y + 1) + ";" + to_string(c.x + 1) + "H";
                                prev_x = p.first;
                                prev_y = p.second;

                                const int fg = (static_cast<int>(c.ARGB.r) << 16) | (static_cast<int>(c.ARGB.g) << 8) | static_cast<int>(c.ARGB.b);

                                if (fg != prev_fg) {
                                    out += "\033[38;2;" + to_string(static_cast<int>(c.ARGB.r)) + ";" + to_string(static_cast<int>(c.ARGB.g)) + ";" + to_string(static_cast<int>(c.ARGB.b)) + "m";
                                    prev_fg = fg;
                                }

                                if (isTransparentBg(c.Back_ARGB)) {
                                    if (prev_bg_set) {
                                        out += "\033[49m";
                                        prev_bg = -1;
                                        prev_bg_set = false;
                                    }
                                } else {
                                    const int bg = (static_cast<int>(c.Back_ARGB.r) << 16) | (static_cast<int>(c.Back_ARGB.g) << 8) | static_cast<int>(c.Back_ARGB.b);
                                    if (!prev_bg_set || bg != prev_bg) {
                                        out += "\033[48;2;" + to_string(static_cast<int>(c.Back_ARGB.r)) + ";" + to_string(static_cast<int>(c.Back_ARGB.g)) + ";" + to_string(static_cast<int>(c.Back_ARGB.b)) + "m";
                                        prev_bg = bg;
                                        prev_bg_set = true;
                                    }
                                }

                                out += c.convertCHAR32toCHAR(c.c);
                            }
                            out += "\033[0m";

                            remaining.fetch_sub(1, memory_order_release);
                        });
                    }

                    while (remaining.load(memory_order_acquire) > 0) {
                        this_thread::yield();
                    }

                    {
                        lock_guard<mutex> lock(mtx_write);
                        for (const auto& [p, _] : local_erase) {
                            frame.erase(p);
                        }
                        for (int th = 0; th < 4; ++th) {
                            for (const auto& [p, c] : updated[th]) {
                                if (c.z == INT_MIN) {
                                    frame.erase(p);
                                } else {
                                    frame[p] = c;
                                }
                            }
                        }
                    }

                    string framebuffer;
                    size_t total = 32;
                    for (int th = 0; th < 4; ++th) total += tileBuf[th].size();
                    framebuffer.reserve(total);

                    if (size_changed) {
                        framebuffer += "\033[0m\033[2J\033[1;1H";
                    }
                    for (int th = 0; th < 4; ++th) framebuffer += tileBuf[th];
                    framebuffer += "\033[?25l";

                    size_t sent = 0;
                    while (sent < framebuffer.size()) {
                        ssize_t n = write(STDOUT_FILENO, framebuffer.data() + sent, framebuffer.size() - sent);
                        if (n < 0) {
                            if (errno == EINTR) continue;
                            break;
                        }
                        sent += static_cast<size_t>(n);
                    }
                }

            private:
                vector<Cell> change;
                unordered_map<pair<int, int>, Cell, Cell::PairHash> erase_frame;
                unordered_map<pair<int, int>, Cell, Cell::PairHash> frame;
                mutex mtx_write;
                pair<int, int> last_terminal_sizes; // Speichert die letzte Größe des Terminals (wichtig beim verkleinern/vergrößern)
        };

        /*
        
            Audio Ausgabe
        
        */
        class Audio {
            public:
                Audio() = default;
                ~Audio() { shutdown(); }

                Audio(const Audio&) = delete;
                Audio& operator=(const Audio&) = delete;

                struct SoundDeleter {
                    void operator()(ma_sound* sound) const noexcept {
                        if (sound) {
                            ma_sound_uninit(sound);
                            delete sound;
                        }
                    }
                };
                using SoundPtr = unique_ptr<ma_sound, SoundDeleter>;

                int initSound(const string& path, bool async = true, bool loop = false) {
                    if (shutting_down.load(memory_order_acquire)) {
                        return -10;
                    }

                    {
                        lock_guard<mutex> lock(mtx);
                        if (!ensureEngineLocked()) {
                            return -1;
                        }
                        if (holding_sound.find(path) != holding_sound.end()) {
                            return -3;
                        }
                    }

                    SoundPtr sound(new ma_sound);
                    ma_result res;
                    {
                        lock_guard<mutex> lock(mtx);
                        if (!initialized || shutting_down.load(memory_order_acquire)) {
                            return -10;
                        }
                        res = ma_sound_init_from_file(&engine, path.c_str(), 0, nullptr, nullptr, sound.get());
                    }
                    if (res != MA_SUCCESS) {
                        return -2;
                    }

                    if (loop) {
                        ma_sound_set_looping(sound.get(), MA_TRUE);
                    }

                    ma_sound* raw_sound = sound.get();
                    {
                        lock_guard<mutex> lock(mtx);
                        if (holding_sound.find(path) != holding_sound.end()) {
                            return -3;
                        }
                        holding_sound.emplace(path, move(sound));
                    }

                    ma_sound_start(raw_sound);

                    if (!loop && !async) {
                        while (!shutting_down.load(memory_order_acquire) &&
                            ma_sound_is_playing(raw_sound) == MA_TRUE) {
                            this_thread::sleep_for(chrono::milliseconds(50));
                        }
                        uninitSound(path);
                    }

                    return 0;
                }

                // Räumt abgelaufene One-Shot-Sounds im Game-Loop auf (kein Detached-Thread nötig)
                void pollFinished() {
                    if (shutting_down.load(memory_order_acquire)) {
                        return;
                    }

                    lock_guard<mutex> lock(mtx);
                    for (auto it = holding_sound.begin(); it != holding_sound.end(); ) {
                        ma_sound* s = it->second.get();
                        if (s && ma_sound_is_playing(s) == MA_FALSE && ma_sound_at_end(s) == MA_TRUE) {
                            it = holding_sound.erase(it);
                        } else {
                            ++it;
                        }
                    }
                }

                int uninitSound(const string& path) {
                    lock_guard<mutex> lock(mtx);
                    auto it = holding_sound.find(path);
                    if (it != holding_sound.end()) {
                        holding_sound.erase(it); // SoundDeleter ruft ma_sound_uninit + delete
                    }
                    return 0;
                }

                void PauseResumeSound(const string& path) {
                    ma_sound* sound = nullptr;
                    {
                        lock_guard<mutex> lock(mtx);
                        auto it = holding_sound.find(path);
                        if (it == holding_sound.end()) {
                            return;
                        }
                        sound = it->second.get();
                        if (!sound) {
                            return;
                        }
                        if (ma_sound_is_playing(sound) == MA_TRUE) {
                            ma_sound_stop(sound);
                        } else {
                            ma_sound_start(sound);
                        }
                    }
                }

                // Nur sicher, solange der Aufrufer den Sound nicht parallel per uninitSound()/shutdown() löscht
                ma_sound* getSoundPTR(const string& path) {
                    lock_guard<mutex> lock(mtx);
                    auto it = holding_sound.find(path);
                    return (it != holding_sound.end()) ? it->second.get() : nullptr;
                }

                void shutdown() {
                    bool expected = false;
                    if (!shutting_down.compare_exchange_strong(expected, true, memory_order_acq_rel)) {
                        return;
                    }

                    lock_guard<mutex> lock(mtx);
                    holding_sound.clear(); // alle ma_sound vor ma_engine_uninit freigeben
                    if (initialized) {
                        ma_engine_uninit(&engine);
                        initialized = false;
                    }
                }

            private:
                bool ensureEngineLocked() {
                    if (initialized) {
                        return true;
                    }
                    ma_engine_config cfg = ma_engine_config_init();
                    if (ma_engine_init(&cfg, &engine) != MA_SUCCESS) {
                        return false;
                    }
                    initialized = true;
                    return true;
                }

                ma_engine engine{};
                bool initialized = false;
                atomic<bool> shutting_down{false};
                unordered_map<string, SoundPtr> holding_sound;
                mutex mtx;
        };

        #ifndef PI
            #define PI 3.1415926535897932384626433
        #endif

        /*
        
            Formen
        
        */
        namespace Shapes {
                struct Line {
                    Cell a;
                    Cell b;
                    vector<Cell> l;
                    int z;

                    explicit Line(int Z) : z(Z) {}

                    void calculate_line(Cell& d, Cell& e, char32_t c, Color color, Color bg = Color(0, 0, 0), bool change = false) {
                        if (((a == d && b == e) || (a == e && b == d)) && !change) return;
                        l.clear();

                        int x0 = d.x, y0 = d.y;
                        int x1 = e.x, y1 = e.y;
                        a = d;
                        b = e;

                        int dx = abs(x0 - x1);
                        int dy = abs(y0 - y1);
                        int sx = (x0 < x1) ? 1 : -1;
                        int sy = (y0 < y1) ? 1 : -1;
                        int err = dx - dy;

                        while (true) {
                            l.emplace_back(x0, y0, z, color, bg, c);
                            if (x0 == x1 && y0 == y1) break;
                            int e2 = 2 * err;
                            if (e2 > -dy) { err -= dy; x0 += sx; }
                            if (e2 <  dx) { err += dx; y0 += sy; }
                        }
                    }

                    Line& operator=(const Line& o) {
                        if (this == &o) return *this;
                        a = o.a;
                        b = o.b;
                        z = o.z;
                        l = o.l;
                        return *this;
                    }

                    void operator+=(const Line& o) {
                        l.insert(l.end(), o.l.begin(), o.l.end());
                    }

                    vector<Cell>* getLine() { return &l; }
                };

                struct Circle {
                    Cell a;
                    Cell b;
                    vector<Cell> l;
                    vector<Cell> clean;
                    int z;

                    explicit Circle(int Z) : z(Z) {}

                    void calculate_circle(Cell& d, Cell& e, char32_t c, Color color, Color bg = Color(0, 0, 0), bool change = false, double aspect = 0.5) {
                        if (((a == d && b == e) || (a == e && b == d)) && !change) return;

                        a = d;
                        b = e;
                        clean = move(l);
                        l.clear();

                        const double xc = static_cast<double>(d.x);
                        const double yc = static_cast<double>(d.y);
                        const double dx = static_cast<double>(e.x - d.x);
                        const double dy = static_cast<double>(e.y - d.y);

                        const double safeAspect = (aspect > 0.0) ? aspect : 1.0;
                        const double rPhys = hypot(dx * safeAspect, dy);

                        if (rPhys == 0.0) {
                            l.emplace_back(d.x, d.y, z, color, bg, c);
                            return;
                        }

                        const double step = max(0.005, 0.25 / rPhys);
                        for (double angle = 0.0; angle < 2.0 * PI; angle += step) {
                            const double x = xc + (cos(angle) * rPhys) / safeAspect;
                            const double y = yc + sin(angle) * rPhys;
                            l.emplace_back(static_cast<int>(round(x)), static_cast<int>(round(y)), z, color, bg, c);
                        }
                    }

                    Circle& operator=(const Circle& o) {
                        if (this == &o) return *this;
                        a = o.a;
                        b = o.b;
                        z = o.z;
                        l = o.l;
                        clean = o.clean;
                        return *this;
                    }

                    void operator+=(const Circle& o) {
                        l.insert(l.end(), o.l.begin(), o.l.end());
                    }

                    vector<Cell>* getCircle() { return &l; }
                };

                struct Polygon {
                    unordered_set<Cell, Cell::Cell_Hash> exist;
                    vector<Cell> l;
                    vector<Cell> clean;
                    int z;

                    explicit Polygon(int Z) : z(Z) {}

                    void calculate_polygon(const unordered_set<Cell, Cell::Cell_Hash>& xy, char32_t c, Color color, Color bg = Color(0, 0, 0), bool change = false) {
                        if (exist == xy && !change) return;

                        exist = xy;
                        clean = move(l);
                        l.clear();

                        if (xy.size() < 2) return;

                        vector<Cell> tmp(xy.begin(), xy.end());

                        double cx = 0.0, cy = 0.0;
                        for (const auto& p : tmp) {
                            cx += p.x;
                            cy += p.y;
                        }
                        cx /= static_cast<double>(tmp.size());
                        cy /= static_cast<double>(tmp.size());

                        sort(tmp.begin(), tmp.end(), [cx, cy](const Cell& lhs, const Cell& rhs) {
                            const double aa = atan2(lhs.y - cy, lhs.x - cx);
                            const double ab = atan2(rhs.y - cy, rhs.x - cx);
                            if (aa != ab) return aa < ab;
                            const double da = (lhs.x - cx) * (lhs.x - cx) + (lhs.y - cy) * (lhs.y - cy);
                            const double db = (rhs.x - cx) * (rhs.x - cx) + (rhs.y - cy) * (rhs.y - cy);
                            return da < db;
                        });

                        auto draw_line = [&](const Cell& d, const Cell& e) {
                            int x0 = d.x, y0 = d.y;
                            int x1 = e.x, y1 = e.y;
                            int dx = abs(x1 - x0);
                            int dy = abs(y1 - y0);
                            int sx = (x0 < x1) ? 1 : -1;
                            int sy = (y0 < y1) ? 1 : -1;
                            int err = dx - dy;

                            while (true) {
                                l.emplace_back(x0, y0, z, color, bg, c);
                                if (x0 == x1 && y0 == y1) break;
                                int e2 = err << 1;
                                if (e2 > -dy) { err -= dy; x0 += sx; }
                                if (e2 <  dx) { err += dx; y0 += sy; }
                            }
                        };

                        for (size_t i = 0; i + 1 < tmp.size(); ++i) draw_line(tmp[i], tmp[i + 1]);
                        draw_line(tmp.back(), tmp.front());
                    }

                    Polygon& operator=(const Polygon& o) {
                        if (this == &o) return *this;
                        exist = o.exist;
                        z = o.z;
                        l = o.l;
                        clean = o.clean;
                        return *this;
                    }

                    void operator+=(const Polygon& o) {
                        l.insert(l.end(), o.l.begin(), o.l.end());
                    }

                    vector<Cell>* getPolygon() { return &l; }
                };

                struct Ellipse {
                    vector<Cell> exist;
                    vector<Cell> l;
                    vector<Cell> clean;
                    int z;

                    explicit Ellipse(int Z) : z(Z) {}

                    void calculate_ellipse(Cell p1, float r1, float r2, char32_t c, Color color, Color bg = Color(0, 0, 0)) {
                        clean = move(l);
                        l.clear();
                        r1 *= 2.0f;

                        const int x0 = p1.x;
                        const int y0 = p1.y;
                        int x = 0;
                        int y = static_cast<int>(r2);
                        const int rx2 = static_cast<int>(r1 * r1);
                        const int ry2 = static_cast<int>(r2 * r2);
                        const int tworx2 = 2 * rx2;
                        const int twory2 = 2 * ry2;
                        int px = 0;
                        int py = tworx2 * y;

                        auto plot = [&](int dx, int dy) {
                            l.emplace_back(x0 + dx, y0 + dy, z, color, bg, c);
                            l.emplace_back(x0 - dx, y0 + dy, z, color, bg, c);
                            l.emplace_back(x0 + dx, y0 - dy, z, color, bg, c);
                            l.emplace_back(x0 - dx, y0 - dy, z, color, bg, c);
                        };

                        int p = static_cast<int>(ry2 - (rx2 * r2) + (0.25f * rx2));
                        while (px < py) {
                            plot(x, y);
                            ++x;
                            px += twory2;
                            if (p < 0) {
                                p += ry2 + px;
                            } else {
                                --y;
                                py -= tworx2;
                                p += ry2 + px - py;
                            }
                        }

                        p = static_cast<int>(ry2 * (x + 0.5f) * (x + 0.5f) + rx2 * (y - 1) * (y - 1) - rx2 * ry2);
                        while (y >= 0) {
                            plot(x, y);
                            --y;
                            py -= tworx2;
                            if (p > 0) {
                                p += rx2 - py;
                            } else {
                                ++x;
                                px += twory2;
                                p += rx2 - py + px;
                            }
                        }
                    }

                    Ellipse& operator=(const Ellipse& o) {
                        if (this == &o) return *this;
                        exist = o.exist;
                        z = o.z;
                        l = o.l;
                        clean = o.clean;
                        return *this;
                    }

                    void operator+=(const Ellipse& o) {
                        l.insert(l.end(), o.l.begin(), o.l.end());
                    }

                    vector<Cell>* getEllipse() { return &l; }
                };

                /*
                
                    Transformationen

                */
                class Transformation {
                    public:
                        struct TransformBase {
                            vector<Cell> points;
                            double cx = 0.0;
                            double cy = 0.0;
                        };

                        static TransformBase capture(const vector<Cell>& pts) {
                            TransformBase base;
                            base.points = pts;
                            if (!pts.empty()) {
                                for (const auto& p : pts) {
                                    base.cx += p.x;
                                    base.cy += p.y;
                                }
                                base.cx /= static_cast<double>(pts.size());
                                base.cy /= static_cast<double>(pts.size());
                            }
                            return base;
                        }

                        static void stitchLine(vector<Cell>& dst, int x0, int y0, int x1, int y1,
                                            int z, Color fg, Color bg, char32_t ch) {
                            int dx = abs(x1 - x0);
                            int dy = abs(y1 - y0);
                            int sx = (x0 < x1) ? 1 : -1;
                            int sy = (y0 < y1) ? 1 : -1;
                            int err = dx - dy;

                            while (true) {
                                dst.emplace_back(x0, y0, z, fg, bg, ch);
                                if (x0 == x1 && y0 == y1) break;
                                int e2 = 2 * err;
                                if (e2 > -dy) { err -= dy; x0 += sx; }
                                if (e2 <  dx) { err += dx; y0 += sy; }
                            }
                        }

                        static void applyTransform(const TransformBase& base, vector<Cell>* out,
                                                double deg, double scaleFactor, double aspectX = 0.5,
                                                bool closeLoop = true) {
                            if (!out || base.points.empty()) return;

                            const double rad = deg * PI / 180.0;
                            const double cosA = cos(rad);
                            const double sinA = sin(rad);
                            const double safeAspect = (aspectX != 0.0) ? aspectX : 1.0;

                            vector<pair<int, int>> pts;
                            pts.reserve(base.points.size());

                            for (const auto& src : base.points) {
                                const double px = (static_cast<double>(src.x) - base.cx) * safeAspect * scaleFactor;
                                const double py = (static_cast<double>(src.y) - base.cy) * scaleFactor;

                                const double rpx = px * cosA - py * sinA;
                                const double rpy = px * sinA + py * cosA;

                                const int x = static_cast<int>(lround(base.cx + rpx / safeAspect));
                                const int y = static_cast<int>(lround(base.cy + rpy));
                                pts.emplace_back(x, y);
                            }

                            if (closeLoop && pts.size() >= 3) {
                                sort(pts.begin(), pts.end());
                                pts.erase(unique(pts.begin(), pts.end()), pts.end());

                                double meanX = 0.0, meanY = 0.0;
                                for (const auto& [x, y] : pts) {
                                    meanX += x;
                                    meanY += y;
                                }
                                meanX /= static_cast<double>(pts.size());
                                meanY /= static_cast<double>(pts.size());

                                stable_sort(pts.begin(), pts.end(),
                                    [meanX, meanY](const auto& a, const auto& b) {
                                        return atan2(a.second - meanY, a.first - meanX) <
                                            atan2(b.second - meanY, b.first - meanX);
                                    });
                            }

                            const Cell& ref = base.points.front();
                            vector<Cell> stitched;
                            stitched.reserve(pts.size() * 2);

                            for (size_t i = 0; i + 1 < pts.size(); ++i) {
                                stitchLine(stitched, pts[i].first, pts[i].second,
                                        pts[i + 1].first, pts[i + 1].second,
                                        ref.z, ref.ARGB, ref.Back_ARGB, ref.c);
                            }
                            if (closeLoop && pts.size() >= 2) {
                                stitchLine(stitched, pts.back().first, pts.back().second,
                                        pts.front().first, pts.front().second,
                                        ref.z, ref.ARGB, ref.Back_ARGB, ref.c);
                            }

                            // Doppelte Randzellen nach dem Stitchen entfernen (verhindert 1-Zell-Ausreißer)
                            unordered_set<uint64_t> seen;
                            seen.reserve(stitched.size() * 2);
                            out->clear();
                            out->reserve(stitched.size());

                            for (const auto& cell : stitched) {
                                const uint64_t key = (static_cast<uint64_t>(static_cast<uint32_t>(cell.x)) << 32) |
                                                    static_cast<uint64_t>(static_cast<uint32_t>(cell.y));
                                if (seen.insert(key).second) {
                                    out->push_back(cell);
                                }
                            }
                        }

                        int fill_shape(vector<Cell>* list, Color color, uint32_t c,
                                    Color bg = Color(0, 0, 0), int maxSteps = 200000) {
                            if (!list || list->empty()) return 0;

                            auto packKey = [](int x, int y) -> uint64_t {
                                return (static_cast<uint64_t>(static_cast<uint32_t>(x)) << 32) |
                                    static_cast<uint64_t>(static_cast<uint32_t>(y));
                            };

                            unordered_set<uint64_t> border;
                            border.reserve(list->size() * 2);

                            long long sumX = 0, sumY = 0;
                            int minX = (*list)[0].x, maxX = (*list)[0].x;
                            int minY = (*list)[0].y, maxY = (*list)[0].y;
                            const int z = (*list)[0].z;

                            for (const auto& p : *list) {
                                border.insert(packKey(p.x, p.y));
                                sumX += p.x;
                                sumY += p.y;
                                minX = min(minX, p.x);
                                maxX = max(maxX, p.x);
                                minY = min(minY, p.y);
                                maxY = max(maxY, p.y);
                            }

                            const int boundMinX = minX - 1, boundMaxX = maxX + 1;
                            const int boundMinY = minY - 1, boundMaxY = maxY + 1;

                            int sx = static_cast<int>(sumX / static_cast<long long>(list->size()));
                            int sy = static_cast<int>(sumY / static_cast<long long>(list->size()));

                            auto isBorder = [&](int x, int y) {
                                return border.find(packKey(x, y)) != border.end();
                            };

                            if (isBorder(sx, sy)) {
                                static const int off[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
                                bool found = false;
                                for (const auto& o : off) {
                                    if (!isBorder(sx + o[0], sy + o[1])) {
                                        sx += o[0];
                                        sy += o[1];
                                        found = true;
                                        break;
                                    }
                                }
                                if (!found) return 0;
                            }

                            stack<pair<int, int>> st;
                            st.push({sx, sy});

                            unordered_set<uint64_t> visited;
                            visited.reserve(1024);

                            vector<Cell> fillPts;
                            int filled = 0;
                            bool hitBoundary = false;

                            while (!st.empty() && filled < maxSteps) {
                                auto [x, y] = st.top();
                                st.pop();

                                if (x <= boundMinX || x >= boundMaxX || y <= boundMinY || y >= boundMaxY) {
                                    hitBoundary = true;
                                    continue;
                                }

                                const uint64_t key = packKey(x, y);
                                if (visited.find(key) != visited.end()) continue;
                                visited.insert(key);

                                if (isBorder(x, y)) continue;

                                fillPts.emplace_back(x, y, z, color, bg, c);
                                ++filled;

                                st.push({x + 1, y});
                                st.push({x - 1, y});
                                st.push({x, y + 1});
                                st.push({x, y - 1});
                            }

                            if (hitBoundary) return 0;

                            list->insert(list->end(), fillPts.begin(), fillPts.end());
                            return filled;
                        }

                        int rotation(vector<Cell>* xy, double deg, double aspectX = 0.5, bool closeLoop = true) {
                            if (!xy || xy->empty()) return -1;
                            TransformBase base = capture(*xy);
                            applyTransform(base, xy, deg, 1.0, aspectX, closeLoop);
                            return 0;
                        }

                        int scale(vector<Cell>* xy, float scaleFactor, double aspectX = 0.5, bool closeLoop = true) {
                            if (!xy || xy->size() < 3) return -1;
                            TransformBase base = capture(*xy);
                            applyTransform(base, xy, 0.0, static_cast<double>(scaleFactor), aspectX, closeLoop);
                            return 0;
                        }

                        bool collision(const vector<Cell>* x, const vector<Cell>* y) {
                            if (!x || !y || x->empty() || y->empty()) return false;

                            auto packKey = [](const Cell& p) -> uint64_t {
                                return (static_cast<uint64_t>(static_cast<uint32_t>(p.x)) << 32) |
                                    static_cast<uint64_t>(static_cast<uint32_t>(p.y));
                            };

                            unordered_set<uint64_t> cells;
                            cells.reserve(y->size() * 2);
                            for (const auto& p : *y) cells.insert(packKey(p));

                            for (const auto& p : *x) {
                                if (cells.find(packKey(p)) != cells.end()) return true;
                            }
                            return false;
                        }
                    };
            };

            enum Key_Inputs {
                A, B, C, D, E, F, G, H, I, J, K, L, M, N, O, P, Q, R, S, T, U, V, W, X, Y, Z,
                DIGIT_0, DIGIT_1, DIGIT_2, DIGIT_3, DIGIT_4, DIGIT_5, DIGIT_6, DIGIT_7, DIGIT_8, DIGIT_9,
                ESCAPE, TAB, CAPS_LOCK, SHIFT_L, SHIFT_R, CTRL_L, CTRL_R, ALT, ALT_GR, WIN_L, WIN_R,
                ENTER, BACKSPACE, SPACE,
                F1, F2, F3, F4, F5, F6, F7, F8, F9, F10, F11, F12,
                PRINT, SCROLL, PAUSE, INSERT, DELETE, HOME, END, PAGE_UP, PAGE_DOWN,
                ARROW_UP, ARROW_DOWN, ARROW_LEFT, ARROW_RIGHT,
                NUM_0, NUM_1, NUM_2, NUM_3, NUM_4, NUM_5, NUM_6, NUM_7, NUM_8, NUM_9,
                NUM_LOCK, NUM_ADD, NUM_SUBTRACT, NUM_MULTIPLE, NUM_DIVIDE, NUM_ENTER, NUM_DOT,
                KEY_COUNT
            };

            class Input {
            public:
                Input() {
                    disable_echo();
                    dev = find_keyboard();
                    if (dev.empty()) {
                        cerr << "Kein Keyboard gefunden!\n";
                        return;
                    }

                    fd = ::open(dev.c_str(), O_RDONLY | O_NONBLOCK | O_CLOEXEC);
                    if (fd < 0) {
                        cerr << "Fehler beim Öffnen: " << strerror(errno) << "\n";
                        fd = -1;
                        return;
                    }

                    sync_key_states();
                }

                ~Input() {
                    if (fd >= 0) {
                        close(fd);
                        fd = -1;
                    }
                    enable_echo();
                }

                Input(const Input&) = delete;
                Input& operator=(const Input&) = delete;

                // Einmal pro Frame aufrufen, um alle ausstehenden evdev-Events zu verarbeiten
                void poll() {
                    prev_down = cur_down;

                    if (fd < 0) {
                        cur_down.fill(false);
                        return;
                    }

                    bool dropping = false;
                    input_event ev{};

                    while (true) {
                        const ssize_t n = ::read(fd, &ev, sizeof(ev));
                        if (n < 0) {
                            if (errno == EINTR) continue;
                            if (errno == EAGAIN || errno == EWOULDBLOCK) break;
                            close(fd);
                            fd = -1;
                            cur_down.fill(false);
                            break;
                        }
                        if (n != static_cast<ssize_t>(sizeof(ev))) break;

                        if (ev.type == EV_SYN) {
                            if (ev.code == SYN_DROPPED) dropping = true;
                            else if (ev.code == SYN_REPORT && dropping) {
                                sync_key_states();
                                dropping = false;
                            }
                            continue;
                        }

                        if (dropping) continue;

                        if (ev.type == EV_KEY) {
                            const int key = map_evcode_to_index(ev.code);
                            if (key >= 0 && key < KEY_COUNT) cur_down[key] = (ev.value == 1 || ev.value == 2);
                        }
                    }
                }

                bool isDown(Key_Inputs input) const {
                    const int idx = static_cast<int>(input);
                    return (idx >= 0 && idx < KEY_COUNT) ? cur_down[idx] : false;
                }

                bool justPressed(Key_Inputs input) const {
                    const int idx = static_cast<int>(input);
                    return (idx >= 0 && idx < KEY_COUNT) ? (cur_down[idx] && !prev_down[idx]) : false;
                }

                bool justReleased(Key_Inputs input) const {
                    const int idx = static_cast<int>(input);
                    return (idx >= 0 && idx < KEY_COUNT) ? (!cur_down[idx] && prev_down[idx]) : false;
                }

                // Kompatibilität zu deinem bisherigen Namen
                bool getCurState(Key_Inputs input) {
                    poll();
                    return isDown(input);
                }

                bool getLastState(Key_Inputs input) const {
                    const int idx = static_cast<int>(input);
                    return (idx >= 0 && idx < KEY_COUNT) ? prev_down[idx] : false;
                }

                const string& getDevicePath() const { return dev; }
                bool isReady() const { return fd >= 0; }

            private:
                int fd = -1;
                string dev;
                array<bool, KEY_COUNT> cur_down{};
                array<bool, KEY_COUNT> prev_down{};
                bool echo_disabled = false;
                termios saved_termios{};

                static bool test_bit(const unsigned long* mask, int bit) {
                    return (mask[bit / (8 * sizeof(unsigned long))] >> (bit % (8 * sizeof(unsigned long)))) & 1UL;
                }

                bool can_open_keyboard(const string& path) const {
                    const int test_fd = ::open(path.c_str(), O_RDONLY | O_NONBLOCK | O_CLOEXEC);
                    if (test_fd < 0) return false;

                    unsigned long ev_bits[(EV_MAX + 8 * sizeof(unsigned long)) / (8 * sizeof(unsigned long))]{};
                    unsigned long key_bits[(KEY_MAX + 8 * sizeof(unsigned long)) / (8 * sizeof(unsigned long))]{};

                    const bool ok =
                        (::ioctl(test_fd, EVIOCGBIT(0, sizeof(ev_bits)), ev_bits) >= 0) &&
                        test_bit(ev_bits, EV_KEY) &&
                        (::ioctl(test_fd, EVIOCGBIT(EV_KEY, sizeof(key_bits)), key_bits) >= 0) &&
                        (test_bit(key_bits, KEY_A) || test_bit(key_bits, KEY_SPACE) || test_bit(key_bits, KEY_ENTER));

                    ::close(test_fd);
                    return ok;
                }

                string find_keyboard() const {
                    namespace fs = filesystem;
                    const fs::path by_path("/dev/input/by-path");
                    error_code ec;

                    if (fs::exists(by_path, ec)) {
                        for (const auto& entry : fs::directory_iterator(by_path, ec)) {
                            const string name = entry.path().filename().string();
                            if (name.find("kbd") == string::npos) continue;
                            const fs::path resolved = fs::canonical(entry.path(), ec);
                            if (!ec && can_open_keyboard(resolved.string())) {
                                return resolved.string();
                            }
                        }
                    }

                    const fs::path input_dir("/dev/input");
                    if (fs::exists(input_dir, ec)) {
                        for (const auto& entry : fs::directory_iterator(input_dir, ec)) {
                            const string name = entry.path().filename().string();
                            if (name.rfind("event", 0) != 0) continue;
                            if (can_open_keyboard(entry.path().string())) {
                                return entry.path().string();
                            }
                        }
                    }
                    return {};
                }

                void sync_key_states() {
                    cur_down.fill(false);
                    if (fd < 0) return;

                    unsigned long key_state[(KEY_MAX + 8 * sizeof(unsigned long)) / (8 * sizeof(unsigned long))]{};
                    if (::ioctl(fd, EVIOCGKEY(sizeof(key_state)), key_state) < 0) return;

                    for (unsigned int code = 0; code <= KEY_MAX; ++code) {
                        if (!test_bit(key_state, static_cast<int>(code))) continue;
                        const int idx = map_evcode_to_index(code);
                        if (idx >= 0 && idx < KEY_COUNT) {
                            cur_down[idx] = true;
                        }
                    }
                }

                static int map_evcode_to_index(unsigned int code) {
                    switch (code) {
                        case KEY_A: return A; case KEY_B: return B; case KEY_C: return C;
                        case KEY_D: return D; case KEY_E: return E; case KEY_F: return F;
                        case KEY_G: return G; case KEY_H: return H; case KEY_I: return I;
                        case KEY_J: return J; case KEY_K: return K; case KEY_L: return L;
                        case KEY_M: return M; case KEY_N: return N; case KEY_O: return O;
                        case KEY_P: return P; case KEY_Q: return Q; case KEY_R: return R;
                        case KEY_S: return S; case KEY_T: return T; case KEY_U: return U;
                        case KEY_V: return V; case KEY_W: return W; case KEY_X: return X;
                        case KEY_Y: return Y; case KEY_Z: return Z;

                        case KEY_0: return DIGIT_0; case KEY_1: return DIGIT_1; case KEY_2: return DIGIT_2;
                        case KEY_3: return DIGIT_3; case KEY_4: return DIGIT_4; case KEY_5: return DIGIT_5;
                        case KEY_6: return DIGIT_6; case KEY_7: return DIGIT_7; case KEY_8: return DIGIT_8;
                        case KEY_9: return DIGIT_9;

                        case KEY_ESC: return ESCAPE; case KEY_TAB: return TAB; case KEY_CAPSLOCK: return CAPS_LOCK;
                        case KEY_LEFTSHIFT: return SHIFT_L; case KEY_RIGHTSHIFT: return SHIFT_R;
                        case KEY_LEFTCTRL: return CTRL_L; case KEY_RIGHTCTRL: return CTRL_R;
                        case KEY_LEFTALT: return ALT; case KEY_RIGHTALT: return ALT_GR;
                        case KEY_LEFTMETA: return WIN_L; case KEY_RIGHTMETA: return WIN_R;

                        case KEY_ENTER: return ENTER; case KEY_BACKSPACE: return BACKSPACE; case KEY_SPACE: return SPACE;

                        case KEY_F1: return F1; case KEY_F2: return F2; case KEY_F3: return F3; case KEY_F4: return F4;
                        case KEY_F5: return F5; case KEY_F6: return F6; case KEY_F7: return F7; case KEY_F8: return F8;
                        case KEY_F9: return F9; case KEY_F10: return F10; case KEY_F11: return F11; case KEY_F12: return F12;

                        case KEY_SYSRQ: return PRINT; case KEY_SCROLLLOCK: return SCROLL; case KEY_PAUSE: return PAUSE;
                        case KEY_INSERT: return INSERT; case KEY_DELETE: return DELETE; case KEY_HOME: return HOME;
                        case KEY_END: return END; case KEY_PAGEUP: return PAGE_UP; case KEY_PAGEDOWN: return PAGE_DOWN;

                        case KEY_UP: return ARROW_UP; case KEY_DOWN: return ARROW_DOWN;
                        case KEY_LEFT: return ARROW_LEFT; case KEY_RIGHT: return ARROW_RIGHT;

                        case KEY_KP0: return NUM_0; case KEY_KP1: return NUM_1; case KEY_KP2: return NUM_2;
                        case KEY_KP3: return NUM_3; case KEY_KP4: return NUM_4; case KEY_KP5: return NUM_5;
                        case KEY_KP6: return NUM_6; case KEY_KP7: return NUM_7; case KEY_KP8: return NUM_8;
                        case KEY_KP9: return NUM_9;
                        case KEY_NUMLOCK: return NUM_LOCK; case KEY_KPPLUS: return NUM_ADD; case KEY_KPMINUS: return NUM_SUBTRACT;
                        case KEY_KPASTERISK: return NUM_MULTIPLE; case KEY_KPSLASH: return NUM_DIVIDE;
                        case KEY_KPENTER: return NUM_ENTER; case KEY_KPDOT: return NUM_DOT;
                        default: return -1;
                    }
                }

                void disable_echo() {
                    if (!isatty(STDIN_FILENO)) return;
                    if (tcgetattr(STDIN_FILENO, &saved_termios) != 0) return;
                    termios raw = saved_termios;
                    raw.c_lflag &= ~ECHO;
                    if (tcsetattr(STDIN_FILENO, TCSANOW, &raw) == 0) {
                        echo_disabled = true;
                    }
                }

                void enable_echo() {
                    if (!echo_disabled || !isatty(STDIN_FILENO)) return;
                    tcsetattr(STDIN_FILENO, TCSANOW, &saved_termios);
                    echo_disabled = false;
                }
            };
};