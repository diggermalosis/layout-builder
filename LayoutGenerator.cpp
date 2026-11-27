#include "LayoutGenerator.hpp"

#include <algorithm>
#include <cmath>
#include <random>

namespace lb {
namespace {

// ---------------------------------------------------------------------------
// World constants
// ---------------------------------------------------------------------------
constexpr float U = 30.f;           // one block
constexpr float GROUND_Y = 105.f;   // centre of the lowest block row in the editor
constexpr int FLY_ROWS = 10;        // playable height of ship / ufo / wave / ball sections

// Geometry Dash object IDs
namespace obj {
constexpr int Block = 1;
constexpr int Spike = 8;
constexpr int YellowPad = 35;
constexpr int YellowOrb = 36;
constexpr int CubePortal = 12;
constexpr int ShipPortal = 13;
constexpr int BallPortal = 47;
constexpr int UfoPortal = 111;
constexpr int WavePortal = 660;
}

struct SpeedInfo {
    int portal;
    float ups;  // units per second
    char const* name;
};

constexpr SpeedInfo SPEEDS[] = {
    {201, 311.58f, "1x"},
    {202, 387.42f, "2x"},
    {203, 468.00f, "3x"},
    {1334, 576.00f, "4x"},
};

enum class Mode { Cube, Ship, Ball, Ufo, Wave };

char const* modeName(Mode m) {
    switch (m) {
        case Mode::Cube: return "Cube";
        case Mode::Ship: return "Ship";
        case Mode::Ball: return "Ball";
        case Mode::Ufo: return "UFO";
        case Mode::Wave: return "Wave";
    }
    return "?";
}

int portalFor(Mode m) {
    switch (m) {
        case Mode::Ship: return obj::ShipPortal;
        case Mode::Ball: return obj::BallPortal;
        case Mode::Ufo: return obj::UfoPortal;
        case Mode::Wave: return obj::WavePortal;
        default: return obj::CubePortal;
    }
}

// Per difficulty tuning ------------------------------------------------------
struct DiffInfo {
    float usage;     // how much of the cube's jump capability obstacles may use
    float slack;     // extra free blocks required between two separate jumps
    int extraGap;    // random extra blocks between obstacles (bigger = emptier)
    int maxOrbs;     // max orbs in an orb chain
    int maxSpeed;    // highest speed index allowed
    float ballTime;  // seconds the ball gets between gravity flips
};

constexpr DiffInfo DIFFS[] = {
    {0.50f, 1.6f, 4, 0, 0, 0.62f},  // Easy
    {0.62f, 1.1f, 3, 1, 0, 0.54f},  // Normal
    {0.72f, 0.7f, 2, 2, 1, 0.48f},  // Hard
    {0.80f, 0.4f, 2, 2, 2, 0.43f},  // Harder
    {0.88f, 0.2f, 1, 3, 3, 0.39f},  // Insane
};

struct FlyCfg {
    int gapMin;
    int gapMax;
    float slope;        // rows the corridor may move per column
    int segMin;         // min columns per straight segment
    int segMax;
    float bumpChance;   // chance of a 1-row bump in flat segments
};

// ---------------------------------------------------------------------------
// Generator
// ---------------------------------------------------------------------------
class Gen {
public:
    explicit Gen(Settings const& s) : m_s(s), m_rng(s.seed) {}

    Result run() {
        int total = std::max(80, m_s.lengthBlocks);
        m_col = 10;  // blank runway at the start
        m_speed = 0;

        Mode prevSpecial = Mode::Cube;
        while (m_col < total - 30) {
            Mode next = Mode::Cube;
            if (m_s.modes != ModeSet::CubeOnly && total - m_col > 90) {
                next = pickSpecial(prevSpecial);
            }

            int newSpeed = pickSpeed(next);
            if (newSpeed != m_speed) {
                m_speed = newSpeed;
                put(SPEEDS[m_speed].portal, m_col, 1.f);
                m_col += 2;
            }

            int cubeLen = (next == Mode::Cube) ? rnd(40, 70) : rnd(26, 44);
            logSection(std::string("Cube @ ") + SPEEDS[m_speed].name, m_col, m_col + cubeLen);
            cubeSegment(cubeLen);

            if (next != Mode::Cube) {
                int len = rnd(30, 50);
                logSection(std::string(modeName(next)) + " @ " + SPEEDS[m_speed].name, m_col, m_col + len);
                special(next, len);
                prevSpecial = next;
            }
        }

        Result r;
        r.objects = std::move(m_out);
        r.sections = std::move(m_log);
        r.columns = m_col;
        return r;
    }

private:
    Settings m_s;
    std::mt19937 m_rng;
    std::vector<Placement> m_out;
    std::vector<std::string> m_log;
    int m_col = 0;
    int m_speed = 0;

    DiffInfo const& D() const { return DIFFS[static_cast<int>(m_s.difficulty)]; }
    int diff() const { return static_cast<int>(m_s.difficulty); }

    // random helpers
    int rnd(int a, int b) {
        if (b < a) std::swap(a, b);
        return std::uniform_int_distribution<int>(a, b)(m_rng);
    }
    float rndf() { return std::uniform_real_distribution<float>(0.f, 1.f)(m_rng); }
    bool chance(float p) { return rndf() < p; }

    // object helpers
    void put(int id, float col, float row, float rot = 0.f) {
        m_out.push_back({id, m_s.startX + U * (col + 0.5f), GROUND_Y + U * row, rot});
    }
    void putUnits(int id, float xUnits, float yRelUnits) {
        m_out.push_back({id, m_s.startX + xUnits, GROUND_Y + yRelUnits, 0.f});
    }
    void logSection(std::string const& name, int a, int b) {
        m_log.push_back(name + "  [" + std::to_string(a) + " - " + std::to_string(b) + "]");
    }

    // physics helpers -------------------------------------------------------
    float ppf() const { return SPEEDS[m_speed].ups / 60.f; }            // px per frame
    float speedFactor() const { return SPEEDS[m_speed].ups / 311.58f; }
    float jumpBlocks() const { return 23.3f * ppf() / U; }              // full jump length
    float airBlocks() const { return 21.1f * ppf() / U; }               // length spent above spike height

    // Free ground needed between two obstacles so they can be jumped one by one.
    int gapAfter() {
        float g = jumpBlocks() - 1.0f + D().slack;
        return static_cast<int>(std::ceil(g)) + rnd(0, D().extraGap);
    }

    // ----------------------------------------------------------------------
    // Planning
    // ----------------------------------------------------------------------
    Mode pickSpecial(Mode prev) {
        std::vector<Mode> pool;
        switch (m_s.modes) {
            case ModeSet::CubeShip: pool = {Mode::Ship}; break;
            case ModeSet::Classic: pool = {Mode::Ship, Mode::Ball, Mode::Ufo}; break;
            case ModeSet::Everything: pool = {Mode::Ship, Mode::Ball, Mode::Ufo, Mode::Wave}; break;
            default: return Mode::Cube;
        }
        if (pool.size() > 1) pool.erase(std::remove(pool.begin(), pool.end(), prev), pool.end());
        return pool[rnd(0, static_cast<int>(pool.size()) - 1)];
    }

    int pickSpeed(Mode next) {
        int cap = D().maxSpeed;
        if (next == Mode::Wave) cap = std::min(cap, 2);
        else if (next != Mode::Cube) cap = std::min(cap, 1);
        int floorSpeed = (m_s.difficulty == Difficulty::Insane) ? 1 : 0;
        cap = std::max(cap, floorSpeed);
        if (m_speed >= floorSpeed && m_speed <= cap && chance(0.55f)) return m_speed;
        return rnd(floorSpeed, cap);
    }

    // ----------------------------------------------------------------------
    // Cube
    // ----------------------------------------------------------------------
    void cubeSegment(int len) {
        m_col += 5;  // calm lead-in after portals / start
        int end = m_col + len;
        while (m_col < end) {
            int used = pickCubePattern();
            m_col += used + gapAfter();
        }
    }

    int pickCubePattern() {
        // weights: spikes, platform, stairs, pad, orbs, breather
        static const float W[5][6] = {
            {5, 3, 2, 1, 0, 1.0f},
            {5, 3, 2, 2, 1, 1.0f},
            {5, 3, 2, 2, 2, 0.5f},
            {5, 3, 3, 2, 3, 0.0f},
            {5, 3, 3, 2, 3, 0.0f},
        };
        float const* w = W[diff()];
        float sum = 0.f;
        for (int i = 0; i < 6; ++i) sum += w[i];
        float r = rndf() * sum;
        int pick = 0;
        for (; pick < 5; ++pick) {
            if (r < w[pick]) break;
            r -= w[pick];
        }
        switch (pick) {
            case 0: return patSpikes();
            case 1: return patPlatform();
            case 2: return patStairs();
            case 3: return patPad();
            case 4: return patOrbs();
            default: return rnd(3, 6);
        }
    }

    // 1-3 spikes in a row
    int patSpikes() {
        int nmax = std::clamp(static_cast<int>(std::floor(airBlocks() * D().usage + 0.3f)), 1, 3);
        int n = rnd(1, nmax);
        for (int i = 0; i < n; ++i) put(obj::Spike, m_col + i, 0.f);
        return n;
    }

    // a 1-block-high platform, sometimes with a spike on top
    int patPlatform() {
        float sf = speedFactor();
        bool spike = diff() >= 1 && chance(0.6f);
        int w;
        int spikeCell = -1;
        if (spike) {
            spikeCell = static_cast<int>(std::ceil(3.3f * sf + D().slack)) + rnd(0, 1);
            w = spikeCell + 2;
        } else {
            w = rnd(3, 6) + static_cast<int>(sf) - 1;
        }
        for (int i = 0; i < w; ++i) put(obj::Block, m_col + i, 0.f);
        if (spike) put(obj::Spike, m_col + spikeCell, 1.f);
        return w;
    }

    // stairs up and down
    int patStairs() {
        float sf = speedFactor();
        int w = static_cast<int>(std::ceil(3.6f * sf));
        if (m_s.difficulty == Difficulty::Easy) ++w;
        std::vector<int> heights = (diff() >= 2) ? std::vector<int>{1, 2, 3, 2, 1} : std::vector<int>{1, 2, 1};
        int col = m_col;
        for (size_t s = 0; s < heights.size(); ++s) {
            int sw = (s + 1 == heights.size()) ? 2 : w;
            for (int i = 0; i < sw; ++i) {
                for (int h = 0; h < heights[s]; ++h) put(obj::Block, col + i, static_cast<float>(h));
            }
            col += sw;
        }
        return col - m_col;
    }

    // yellow pad launching the player over a spike field
    int patPad() {
        float flight = 33.4f * ppf() / U;
        int L = std::clamp(static_cast<int>(std::floor(flight - 2.3f)), 2, 6);
        put(obj::YellowPad, m_col, 0.f);
        for (int i = 1; i <= L; ++i) put(obj::Spike, m_col + i, 0.f);
        return L + 2;
    }

    // chain of yellow orbs over a long spike field. Orb positions come from
    // simulating the cube's jump arc so each orb sits right on the path.
    int patOrbs() {
        int orbs = rnd(1, std::max(1, D().maxOrbs));
        const float g = 0.958f, jump = 11.18f, trig = 36.f;
        float x = 0.f, y = 0.f, vy = jump;
        float p = ppf();
        std::vector<std::pair<float, float>> pts;
        float landX = 0.f;
        for (int f = 0; f < 900; ++f) {
            x += p;
            y += vy;
            vy -= g;
            if (vy < 0.f && static_cast<int>(pts.size()) < orbs && y <= trig) {
                pts.push_back({x, trig});
                vy = jump;
                continue;
            }
            if (vy < 0.f && y <= 0.f) {
                landX = x;
                break;
            }
        }
        float x0 = (m_col + 1) * U;  // take-off reference
        for (auto const& pt : pts) putUnits(obj::YellowOrb, x0 + pt.first, pt.second);

        int firstSpike = m_col + 3;
        int lastSpike = static_cast<int>(std::floor((x0 + landX - 60.f) / U - 0.5f));
        for (int c = firstSpike; c <= lastSpike; ++c) put(obj::Spike, static_cast<float>(c), 0.f);
        int end = static_cast<int>(std::ceil((x0 + landX) / U)) + 1;
        return std::max(end, lastSpike + 2) - m_col;
    }

    // ----------------------------------------------------------------------
    // Special sections
    // ----------------------------------------------------------------------
    void special(Mode mode, int len) {
        put(portalFor(mode), m_col, 1.f);  // entry portal (covers the ground row)
        m_col += 3;
        switch (mode) {
            case Mode::Ship: corridor(len, shipCfg()); break;
            case Mode::Ufo: corridor(len, ufoCfg()); break;
            case Mode::Wave: corridor(len, waveCfg()); break;
            case Mode::Ball: ballSection(len); break;
            default: break;
        }
        // exit: stacked cube portals so the player is caught wherever they are
        if (mode == Mode::Ball) {
            put(obj::CubePortal, m_col, 0.f);
            put(obj::CubePortal, m_col, 3.f);
        } else {
            put(obj::CubePortal, m_col, -1.f);
            put(obj::CubePortal, m_col, 2.f);
            put(obj::CubePortal, m_col, 5.f);
            put(obj::CubePortal, m_col, 8.f);
        }
        m_col += 11;  // room to fall back to the ground
    }

    FlyCfg shipCfg() const {
        static const int gmin[5] = {7, 6, 5, 4, 4};
        static const int gmax[5] = {9, 8, 7, 6, 5};
        float slope = std::clamp(0.45f / speedFactor(), 0.2f, 0.6f);
        return {gmin[diff()], gmax[diff()], slope, 3, 8, 0.35f};
    }
    FlyCfg ufoCfg() const {
        static const int gmin[5] = {8, 7, 6, 5, 5};
        static const int gmax[5] = {9, 9, 8, 7, 6};
        float slope = std::clamp(0.34f / speedFactor(), 0.15f, 0.5f);
        return {gmin[diff()], gmax[diff()], slope, 4, 9, 0.3f};
    }
    FlyCfg waveCfg() const {
        static const int gmin[5] = {7, 6, 5, 4, 3};
        static const int gmax[5] = {8, 7, 6, 5, 4};
        return {gmin[diff()], gmax[diff()], 1.0f, 3, 7, 0.f};
    }

    // Floor + ceiling corridor made of blocks; the gap wanders up and down.
    void corridor(int len, FlyCfg c) {
        const int outro = 10;
        len = std::max(len, 24);
        float pos = 0.f;  // floor height (float)
        int f = 0;
        int gap = 9;
        int targetGap = rnd(c.gapMin, c.gapMax);
        int dir = 0;
        int segLeft = 6;  // flat intro
        int bumpLeft = 0, bumpSide = 0, cooldown = 5;

        for (int i = 0; i < len; ++i) {
            bool inOutro = i >= len - outro;
            int ceilStart;

            if (!inOutro) {
                if (segLeft <= 0) {
                    segLeft = rnd(c.segMin, c.segMax);
                    targetGap = rnd(c.gapMin, c.gapMax);
                    std::vector<int> dirs;
                    if (f > 0) dirs.push_back(-1);
                    if (f + gap < FLY_ROWS) dirs.push_back(1);
                    dirs.push_back(0);
                    if (c.slope >= 1.f && dirs.size() > 1 && chance(0.7f)) dirs.pop_back();  // wave: mostly diagonals
                    dir = dirs[rnd(0, static_cast<int>(dirs.size()) - 1)];
                }
                --segLeft;

                pos += dir * c.slope;
                float maxPos = static_cast<float>(FLY_ROWS - gap);
                if (pos < 0.f) { pos = 0.f; dir = 0; }
                if (pos > maxPos) { pos = maxPos; dir = 0; }
                f = static_cast<int>(std::lround(pos));

                if (dir == 0 && (i % 2 == 0)) {
                    if (gap > targetGap) --gap;
                    else if (gap < targetGap && f + gap + 1 <= FLY_ROWS) ++gap;
                }
                ceilStart = f + gap;
            } else {
                pos = std::max(0.f, pos - 1.f);
                f = static_cast<int>(std::lround(pos));
                gap = std::min(gap + 1, FLY_ROWS - f);
                ceilStart = f + gap;
                bumpLeft = 0;
            }

            int fe = f, ce = ceilStart;
            if (bumpLeft > 0) {
                if (bumpSide == 0) fe += 1; else ce -= 1;
                --bumpLeft;
            } else if (!inOutro && i > 8 && dir == 0 && cooldown <= 0 && gap > c.gapMin &&
                       c.bumpChance > 0.f && chance(c.bumpChance * 0.4f)) {
                bumpLeft = rnd(1, 2);
                bumpSide = rnd(0, 1);
                cooldown = 6;
            } else {
                --cooldown;
            }

            for (int r = 0; r < fe; ++r) put(obj::Block, m_col + i, static_cast<float>(r));
            for (int r = ce; r < FLY_ROWS; ++r) put(obj::Block, m_col + i, static_cast<float>(r));
        }
        m_col += len;
    }

    // Ball: 4-row tunnel, spikes alternate between floor and ceiling.
    void ballSection(int len) {
        const int interior = 4;
        int start = m_col;
        for (int i = 0; i < len; ++i) put(obj::Block, start + i, static_cast<float>(interior));

        float crossBlocks = D().ballTime * SPEEDS[m_speed].ups / U;
        int maxW = (diff() >= 3) ? 3 : 2;
        int c = start + 8;
        int side = 0;  // 0 = spikes on the floor, 1 = on the ceiling
        while (c < start + len - 8) {
            int w = rnd(1, maxW);
            for (int k = 0; k < w; ++k) {
                if (side == 0) put(obj::Spike, c + k, 0.f);
                else put(obj::Spike, c + k, static_cast<float>(interior - 1), 180.f);
            }
            c += w + static_cast<int>(std::ceil(crossBlocks)) + rnd(0, D().extraGap);
            side ^= 1;
        }
        m_col += len;
    }
};

} // namespace

Result generate(Settings const& settings) {
    Gen g(settings);
    return g.run();
}

char const* difficultyName(Difficulty d) {
    switch (d) {
        case Difficulty::Easy: return "Easy";
        case Difficulty::Normal: return "Normal";
        case Difficulty::Hard: return "Hard";
        case Difficulty::Harder: return "Harder";
        case Difficulty::Insane: return "Insane";
    }
    return "?";
}

char const* modeSetName(ModeSet m) {
    switch (m) {
        case ModeSet::CubeOnly: return "Cube only";
        case ModeSet::CubeShip: return "Cube + Ship";
        case ModeSet::Classic: return "Classic";
        case ModeSet::Everything: return "Everything";
    }
    return "?";
}

} // namespace lb
