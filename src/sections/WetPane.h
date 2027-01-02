#pragma once

// Water on a pane of glass that people look through.
//
// Every drop that one can make out is followed on its own: it lands, clings, grows, and lets go once its weight and the
// wind pull harder than the line that holds it (Furmidge). On its way it takes in what it meets. A small one leaves a
// trail of beads, a large one a stream: water in one piece that runs on after it, takes in the drops and streams it
// meets and breaks up into beads once it has run dry. What is too fine for either is kept by the amount in small cells.
// A wiper sweeps all of it up, carries the water along and leaves it at the end of its stroke as a stream along the
// wiped edge. So nothing on the glass repeats, and the water adds up.
//
// Places are metres on the pane, x across to starboard and y up along it. Volumes are cubic millimetres. This file
// knows neither the renderer nor the boat. The angles at which water meets marine glass, its speed on it, the drying
// and the share of the wind that reaches a drop are estimates.
#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/vec2.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <span>
#include <vector>

namespace demo {

class WetPane {
public:
    using P = glm::vec2;

    struct Drop {
        P at{}, way{};    // m, m/s
        float volume = 0; // mm³
        float r = 0;      // mm, of its foot
        float grip = 1;   // of the glass under it
        float tail = 0;   // m of wet glass that still hangs behind it
        float shed = 0;   // mm³ lost since its last bead
        float gap = 0;    // m to the next one
        std::uint32_t seed = 0;
        int feeds = -1;     // the last link of the stream behind it, which runs into it
        bool grown = false; // may touch others now
    };
    // A stream is a chain of these. Each hands its water on to the next.
    struct Link {
        P at{}, way{0, -1};
        float volume = 0; // mm³ on its piece of the way
        float wide = 0;   // m, half of its width: its edges hold on to the glass while it runs dry
        float waits = 0;  // mm³ that have come to the end of a stream
        float runs = 0;   // m/s
        int next = none;
        std::uint32_t seed = 0; // of the drop that has laid it
        bool headed = false;    // a drop runs before it and takes what comes
        char rim = 0;           // 1: along a side of what a blade wipes, 2: along the foot of it
    };
    static constexpr int none = -1, over = -2; // where a stream ends: on the glass, over its edge
    // What cannot be told apart, in cells of `cell` metres.
    struct Cell {
        float beads = 0; // mm³ in the finest drops
        float wet = 0;   // 1 where water has just run: it runs there again more easily
        float smear = 0; // 1 right behind a wet blade
        float film = 0;  // mm of a sea that has come over and has not run off yet
    };
    struct Air {
        P pull{0, -9.81f};         // m/s² along the pane: weight, and what the boat does to it
        P wind{};                  // m/s along the pane
        float rain = 0, spray = 0; // mm of water a second on the pane
        float into = 0;            // m/s against the pane
        float runoff = 0;          // mm³/s that run over its upper edge at each of a few places
        float under = 1e9f;        // m up the pane: a roof that stands out over it keeps the rain off what lies higher
        P still{}, half{1, 1};     // where that air comes to rest, and from there to the edge of the whole front, m
        float dries = 1.f;         // how fast it dries, against a boat in the sun
        bool flies = false;        // an aircraft: the wind turns its streams round (run())
        float fastest = 1.6f;      // m/s: no drop runs faster
        float draws = 1.f;         // how much longer than on a boat the wet track behind a running drop shows
        float thins = 0.f;         // 0 to 1: how far the wind of a flight spreads the drops into a film and takes it off
        // On bent glass both turn from place to place: by the metre across and up, how the part along x and the one
        // along y change.
        std::array<P, 2> pullTurns{}, windTurns{};
        // Round a corner they turn by up to a right angle, and its flank gets less than its front. Then a coarse grid
        // over the chart holds them, which has to stay until the step is done.
        struct Field {
            struct Push {
                P pull{}, wind{};
                float into = 0, rain = 1, spray = 1; // the last two: shares of `rain` and `spray` above
            };
            P low{};
            float pace = 1;
            int columns = 0, rows = 0;
            std::vector<Push> at;
            template <class T>
            T mixed(P p, T Push::* what) const {
                const P f = glm::clamp((p - low) / pace, P(0), P(float(columns - 1), float(rows - 1)) - 1e-3f);
                const int x = int(f.x), y = int(f.y);
                const P t = f - P(x, y);
                const Push* const line = &at[std::size_t(y * columns + x)];
                return glm::mix(glm::mix(line[0].*what, line[1].*what, t.x),
                                glm::mix(line[columns].*what, line[columns + 1].*what, t.x), t.y);
            }
        };
        const Field* field = nullptr;
        static P turned(P way, const std::array<P, 2>& by, P p) {
            return way + P(glm::dot(by[0], p), glm::dot(by[1], p));
        }
        P pullAt(P p) const { return field ? field->mixed(p, &Field::Push::pull) : turned(pull, pullTurns, p); }
        // It parts there and runs out to the sides and up, the faster the nearer it comes to the edge. The shape is
        // that of the flow before a flat plate, its strength is an estimate.
        P at(P p) const {
            const P s = glm::clamp((p - still) / half, -1.f, 1.f);
            const float meets = field ? field->mixed(p, &Field::Push::into) : into;
            return (field ? field->mixed(p, &Field::Push::wind) : turned(wind, windTurns, p)) +
                   P(.9f, .5f) * std::max(meets, 0.f) * s / glm::sqrt(1.6f - s * s);
        }
    };
    struct Edge {
        P low{}, high{}; // of the wiping rubber
    };
    // A tongue of spray crosses the glass. Its footprint moves from foot to tip, in the pane's metres.
    // The thin ends and the flying drops can land clear of the main body.
    struct Jet {
        P foot, tip, radius;
        float mm, drops, delay, duration;
    };
    void splash(const Jet& jet) {
        if (jet.mm > 0.f && m_wiped.empty()) m_wiped.resize(m_cells.size(), -10.f);
        m_jets.push_back(jet);
    }
    bool incoming() const { return !m_jets.empty(); }
    bool brokenSea() const { return m_brokenSea; }

    static constexpr float cell = .005f, tick = 1.f / 120.f;
    static constexpr std::size_t most = 9000;  // drops on a pane
    static constexpr float cellHolds = 1.1f;   // mm³ of beads, then they run together into a drop
    static constexpr float tension = .0728f;   // N/m
    static constexpr float clings = .25f;      // cosine of the receding angle less that of the advancing one
    static constexpr float airy = .50f;        // of the wind reaches a drop so close to the glass
    static constexpr int bins = 48;            // of water along a blade
    static constexpr float pushes = 40.f;      // mm³ of a sea to each of them: a blade throws the rest off the glass
    static constexpr float link = .006f;       // m from one link of a stream to the next
    static constexpr std::size_t links = 9000; // on a pane
    static constexpr float startsAt = 16.f,
                           endsAt = 5.f; // mm³: a running drop as large as this draws a stream, down to that
    static constexpr float parts = 1.6f; // mm³ on a link: with less a stream breaks up into beads, with three times
                                         // that where the wind holds it up and it hardly runs

    // The foot of a drop that meets the glass at 40 degrees, as on glass that has seen some salt: a cubic millimetre
    // stands on a disc of 1.2 mm radius.
    static constexpr float foot = 1.2f;
    static float radius(float volume) { return 1e-3f * foot * std::cbrt(std::max(volume, 0.f)); } // m
    // How much of its full height a stream of this width has left.
    static float height(const Link& l) {
        return std::min(l.volume / (1e3f * link) * 3.35e-6f / std::max(l.wide * l.wide, 1e-12f), 1.f);
    }
    // Half the width of a stream. It lies flatter than a drop, as glass that is wet already draws it out.
    static float halfWidth(float volume) {
        return 1e-3f * std::min(1.83f * std::sqrt(std::max(volume, 0.f) / (1e3f * link)), 5.f);
    }

    WetPane() = default;
    explicit WetPane(std::span<const P> outline, std::uint32_t seed = 0)
        : m_outline(outline.begin(), outline.end()), m_seed(0x5eed + 7919u * seed) {
        m_low = m_high = m_outline.front();
        float twice = 0;
        for (std::size_t i = 0; i < m_outline.size(); ++i) {
            const P a = m_outline[i], b = m_outline[(i + 1) % m_outline.size()];
            twice += a.x * b.y - b.x * a.y;
            m_low = glm::min(m_low, a);
            m_high = glm::max(m_high, a);
        }
        m_area = .5f * std::abs(twice);
        m_columns = int(std::ceil((m_high.x - m_low.x) / cell));
        m_rows = int(std::ceil((m_high.y - m_low.y) / cell));
        m_cells.assign(std::size_t(m_columns * m_rows), {});
        m_inside.resize(m_cells.size());
        m_owedRunoff.assign(std::size_t(std::max(2, int(std::round((m_high.x - m_low.x) / .19f)))), 0.f);
        for (int y = 0; y < m_rows; ++y)
            for (int x = 0; x < m_columns; ++x) m_inside[index(x, y)] = holds(middle(x, y));
    }

    // Advances by whole ticks, so the water is the same at every frame rate. `edge(share)`: the rubber at a share of
    // this frame's time, from 0 to 1.
    template <class Blade>
    void step(float dt, const Air& air, Blade&& edge) {
        m_left += std::min(dt, .1f);
        const int ticks = int(m_left / tick);
        for (int i = 0; i < ticks; ++i) {
            advance(air);
            sweep(edge(float(i + 1) / float(ticks)));
        }
        m_left -= float(ticks) * tick;
    }
    void step(float dt, const Air& air) {
        step(dt, air, [&](float) { return m_edge; });
    }

    // Puts the rubber somewhere without wiping.
    void place(const Edge& edge) {
        m_edge = edge;
        m_carried = {};
        m_foot = 0;
        m_side = 0;
        m_arc = none;
    }
    void dry() {
        m_drops.clear();
        m_links.clear();
        m_jets.clear();
        m_brokenSea = false;
        m_arc = none;
        std::fill(m_cells.begin(), m_cells.end(), Cell{});
        m_carried = {};
        m_foot = 0;
        m_sheet = m_owedRain = m_owedSpray = 0;
        std::fill(m_owedRunoff.begin(), m_owedRunoff.end(), 0.f);
        m_quiet = 100.f;
        m_ran = {};
        m_landed = m_drained = m_dried = 0;
    }
    void add(P at, float volume) {
        if (!holds(at)) return;
        sort();
        m_landed += volume;
        put(at, volume);
    }

    // Puts so many mm on it at once, in drops.
    void scatter(float mm) {
        sort();
        for (float left = mm * m_area * 1e6f; left > 0;) {
            const float across = std::min(.8f - .7f * std::log(1.f - .999f * chance()), 3.6f);
            const float volume = .5236f * across * across * across;
            left -= volume;
            m_landed += volume;
            put(anywhere(), volume, 1.2f);
        }
    }

    std::span<const Drop> drops() const { return m_drops; }
    std::span<const Link> streams() const { return m_links; }
    std::span<const Cell> cells() const { return m_cells; }
    std::span<const float, bins> carried() const { return m_carried; }
    float draws() const { return m_air.draws; }
    float thins() const { return m_air.thins; }
    // Where the air goes at a place of the glass, as of the last step.
    P blows(P p) const { return m_air.at(p); }
    const Edge& edge() const { return m_edge; }
    int side() const { return m_side; }     // to which the blade pushes: 1 to starboard
    float sheet() const { return m_sheet; } // mm: a sea that has come over the bow, where it stands highest
    // Area under a moving film, excluding isolated drops and the damp track a blade leaves.
    float covered() const {
        const auto cells = std::count_if(m_cells.begin(), m_cells.end(), [](const Cell& c) { return c.film > .08f; });
        return std::min(m_area, cell * cell * float(cells));
    }
    // Wet and total areas on one side of a line in the chart. A wing is one sheet, even where we measure
    // the front and the side separately. Only the scenario readings need to walk these cells.
    P areas(P from, P towards) const {
        P count(0);
        for (int y = 0; y < m_rows; ++y)
            for (int x = 0; x < m_columns; ++x) {
                const auto i = index(x, y);
                if (!m_inside[i] || glm::dot(middle(x, y) - from, towards) < 0.f) continue;
                count.y += 1.f;
                if (m_cells[i].film > .08f) count.x += 1.f;
            }
        return count * (cell * cell);
    }
    P ran() const { return m_ran; }         // m: how far its folds have run
    int columns() const { return m_columns; }
    int rows() const { return m_rows; }
    P low() const { return m_low; }
    P high() const { return m_high; }
    float area() const { return m_area; }
    const Cell& at(P p) const { return m_cells[index(column(p.x), row(p.y))]; }

    // All water that is on the glass, that has landed there, that has left it over the edge and into the air.
    double water() const {
        double all = 0;
        for (const auto& d : m_drops) all += d.volume + d.shed;
        for (const auto& l : m_links) all += l.volume + l.waits;
        for (const auto& c : m_cells) all += c.beads + c.film * kCell;
        for (float v : m_carried) all += v;
        return all + m_foot;
    }
    // Nothing on it that shaders/wetglass.hlsl would draw: its limits for the finest drops, a smear and a sea.
    bool bare() const {
        return m_drops.empty() && std::ranges::none_of(m_links, [](const Link& l) { return l.volume > 0; }) &&
               std::ranges::none_of(m_carried, [](float v) { return v > 1e-3f; }) &&
               std::ranges::none_of(m_cells,
                                    [](const Cell& c) { return c.beads > .006f || c.smear > .02f || c.film > .004f; });
    }
    double landed() const { return m_landed; }
    double drained() const { return m_drained; }
    double dried() const { return m_dried; }

    bool holds(P p) const {
        bool in = false;
        for (std::size_t i = 0, j = m_outline.size() - 1; i < m_outline.size(); j = i++) {
            const P a = m_outline[i], b = m_outline[j];
            if ((a.y > p.y) != (b.y > p.y) && p.x < (b.x - a.x) * (p.y - a.y) / (b.y - a.y) + a.x) in = !in;
        }
        return in;
    }

    // Glass is never the same everywhere: salt and fingers hold a drop here and let it go there. Smooth, -1 to 1.
    static float patch(P p) {
        const auto corner = [](int x, int y) {
            std::uint32_t h = std::uint32_t(x) * 374761393u + std::uint32_t(y) * 668265263u;
            h = (h ^ (h >> 13)) * 1274126177u;
            return float((h ^ (h >> 16)) & 0xffffu) / 32767.5f - 1.f;
        };
        const P f = glm::floor(p);
        P t = p - f;
        t = t * t * (3.f - 2.f * t);
        const int x = int(f.x), y = int(f.y);
        return glm::mix(glm::mix(corner(x, y), corner(x + 1, y), t.x),
                        glm::mix(corner(x, y + 1), corner(x + 1, y + 1), t.x), t.y);
    }

private:
    std::vector<P> m_outline;
    P m_low{}, m_high{};
    float m_area = 0; // m²
    int m_columns = 0, m_rows = 0;
    std::vector<Cell> m_cells;
    std::vector<char> m_inside;
    std::vector<Drop> m_drops;
    std::vector<Link> m_links;
    std::vector<Jet> m_jets;
    bool m_brokenSea = false; // a crest with its own leading edges
    std::vector<int> m_first, m_next; // the drops of each cell of the grid that finds neighbours
    std::vector<char> m_floods;       // the blocks of cells that a sea can reach in this tick
    std::vector<int> m_firstLink, m_nextLink, m_moved, m_broken;
    std::vector<float> m_flow;
    Edge m_edge{};
    std::array<float, bins> m_carried{};
    int m_side = 0;
    float m_stroke = -10.f; // when a blade was last on the move
    float m_foot = 0;       // mm³ that hang on the lower end of the blade
    int m_arc = none;       // the last link of the stream that the foot draws
    std::uint32_t m_arcSeed = 0;
    float m_left = 0, m_sheet = 0, m_owedRain = 0, m_owedSpray = 0;
    std::vector<float> m_owedRunoff; // mm³ at each of the places where the roof drips on it
    float m_quiet = 100.f;           // s since the last of a sea came over
    // On the padded grid of the sea: mm of it, at how many it tears, whether it has torn there (0 or 1), what a cell
    // gets in a step, and the share of that which stays on the glass there.
    std::vector<float> m_film, m_tears, m_torn, m_gives, m_takes;
    struct Run {
        int x, y;          // the first cell of a block
        int dx, dy;        // to the cells that get what runs across and up, in that grid
        float aside, rate; // the share of the first, and cells in a step for a millimetre of water
    };
    std::vector<Run> m_runs;
    std::vector<float> m_wiped; // when the blade was here last, kept from the first sea on
    P m_ran{};
    double m_landed = 0, m_drained = 0, m_dried = 0;
    std::uint32_t m_seed = 0x5eed;
    int m_wide = 1, m_tall = 1; // of the grid that finds neighbours
    std::size_t m_turn = 0;
    float m_time = 0;
    Air m_air{};

    static constexpr float kCell = 1e6f * cell * cell; // mm²
    static constexpr int slow = 12;                    // ticks between two looks at what changes slowly
    static constexpr int coarse = 2; // cells to a cell of that grid: wider than any two drops that touch

    std::size_t index(int x, int y) const { return std::size_t(y * m_columns + x); }
    P middle(int x, int y) const { return m_low + cell * (P(x, y) + .5f); }
    int column(float x) const { return std::clamp(int((x - m_low.x) / cell), 0, m_columns - 1); }
    int row(float y) const { return std::clamp(int((y - m_low.y) / cell), 0, m_rows - 1); }

    std::uint32_t bits() {
        m_seed ^= m_seed << 13;
        m_seed ^= m_seed >> 17;
        return m_seed ^= m_seed << 5;
    }
    float chance() { return float(bits() >> 8) / 16777216.f; }
    P anywhere() {
        for (int i = 0; i < 40; ++i) { // a strip that runs round a corner fills little of its chart
            const P p = m_low + (m_high - m_low) * P(chance(), chance());
            if (inside(p)) return p;
        }
        return .5f * (m_low + m_high);
    }
    bool inside(P p) const {
        if (p.x < m_low.x || p.y < m_low.y || p.x >= m_high.x || p.y >= m_high.y) return false;
        return m_inside[index(column(p.x), row(p.y))] != 0;
    }

    int home(P p) const { return (row(p.y) / coarse) * m_wide + column(p.x) / coarse; }
    void sort() {
        m_wide = m_columns / coarse + 1;
        m_tall = m_rows / coarse + 1;
        m_first.assign(std::size_t(m_wide * m_tall), -1);
        m_next.resize(m_drops.size());
        for (std::size_t i = 0; i < m_drops.size(); ++i) {
            auto& first = m_first[std::size_t(home(m_drops[i].at))];
            m_next[i] = first;
            first = int(i);
        }
        m_firstLink.assign(m_first.size(), -1);
        m_nextLink.clear();
        for (std::size_t i = 0; i < m_links.size(); ++i) enter(int(i));
    }
    void enter(int i) {
        auto& first = m_firstLink[std::size_t(home(m_links[std::size_t(i)].at))];
        m_nextLink.push_back(first);
        first = i;
    }
    // The link of a stream that water within `reach` of a place runs into, or -1. Not of the one it has drawn itself.
    int stream(P p, float reach, std::uint32_t own = 0) const {
        const int x = column(p.x) / coarse, y = row(p.y) / coarse;
        int best = -1;
        float nearest = 1.f;
        for (int cy = std::max(y - 1, 0); cy <= std::min(y + 1, m_tall - 1); ++cy)
            for (int cx = std::max(x - 1, 0); cx <= std::min(x + 1, m_wide - 1); ++cx)
                for (int k = m_firstLink[std::size_t(cy * m_wide + cx)]; k >= 0; k = m_nextLink[std::size_t(k)]) {
                    const Link& l = m_links[std::size_t(k)];
                    if (l.volume <= 0 || (own != 0 && l.seed == own)) continue;
                    const P on = l.next >= 0 ? m_links[std::size_t(l.next)].at - l.at : P(0);
                    const P to = p - l.at;
                    const P off = to - on * std::clamp(glm::dot(to, on) / std::max(glm::dot(on, on), 1e-12f), 0.f, 1.f);
                    const float far = glm::length(off) / (reach + l.wide);
                    if (far < nearest) nearest = far, best = k;
                }
        return best;
    }
    int lay(P at, P way, float volume, std::uint32_t seed) {
        m_links.push_back(
            {.at = at, .way = way, .volume = volume, .wide = halfWidth(volume), .runs = .06f, .seed = seed});
        enter(int(m_links.size()) - 1);
        return int(m_links.size()) - 1;
    }
    // Whether the water at a link comes to another: then that one may not run into it, or it would go round for ever.
    bool comesTo(int from, int to) const {
        if (to < 0) return false;
        for (std::size_t i = 0; from >= 0 && i < links; ++i) {
            if (from == to) return true;
            from = m_links[std::size_t(from)].next;
        }
        return false;
    }
    // The stream behind a drop now runs into `to`.
    void leads(Drop& d, int to) {
        if (d.feeds < 0) return;
        auto& l = m_links[std::size_t(d.feeds)];
        if (to != d.feeds) l.next = to;
        l.headed = false;
        d.feeds = -1;
    }
    // Calls f with each drop near a place until it returns false.
    template <class F>
    void around(P p, F&& f) {
        const int x = column(p.x) / coarse, y = row(p.y) / coarse;
        for (int cy = std::max(y - 1, 0); cy <= std::min(y + 1, m_tall - 1); ++cy)
            for (int cx = std::max(x - 1, 0); cx <= std::min(x + 1, m_wide - 1); ++cx)
                for (int k = m_first[std::size_t(cy * m_wide + cx)]; k >= 0; k = m_next[std::size_t(k)])
                    if (m_drops[std::size_t(k)].volume > 0 && !f(m_drops[std::size_t(k)])) return;
    }
    static void size(Drop& d) {
        d.r = foot * std::cbrt(std::max(d.volume, 0.f));
        d.grip = 1.f + .45f * patch(d.at * 90.f);
    }
    void join(Drop& into, Drop& o) {
        if (into.feeds >= 0)
            leads(o, into.feeds);
        else
            std::swap(into.feeds, o.feeds);
        const float all = into.volume + o.volume, share = o.volume / all;
        into.at += (o.at - into.at) * share;
        into.way = glm::mix(into.way, o.way, share);
        into.volume = all;
        into.shed += o.shed;
        into.tail = std::max(into.tail, o.tail);
        into.grown = true;
        o.volume = o.shed = 0;
        size(into);
    }
    void spawn(P at, float volume) {
        Drop d{.at = at, .volume = volume, .gap = .004f + .006f * chance(), .seed = bits(), .grown = true};
        size(d);
        m_drops.push_back(d);
        auto& first = m_first[std::size_t(home(at))];
        m_next.push_back(first);
        first = int(m_drops.size()) - 1;
    }
    // Puts water down. It runs together with what it touches. spreads: how much wider than at rest it is as it lands.
    void put(P at, float volume, float spreads = 1.f) {
        if (volume <= 0) return;
        const float mine = spreads * radius(volume);
        if (const int k = stream(at, .8f * mine); k >= 0) {
            m_links[std::size_t(k)].volume += volume;
            return;
        }
        Drop* near = nullptr;
        around(at, [&](Drop& o) {
            const P to = o.at - at;
            const float touch = mine + .9e-3f * o.r;
            if (glm::dot(to, to) < touch * touch && (!near || o.volume > near->volume)) near = &o;
            return true;
        });
        if (near) {
            const float share = volume / (volume + near->volume);
            near->at += (at - near->at) * share;
            near->volume += volume;
            near->grown = true;
            size(*near);
            return;
        }
        auto& c = m_cells[index(column(at.x), row(at.y))];
        if (volume < .35f || m_drops.size() >= most) {
            c.beads += volume;
            if (c.beads < cellHolds) return;
            if (m_drops.size() >= most) { // full: the next drop takes it in
                Drop* next = nullptr;
                float nearest = 1.f;
                around(at, [&](Drop& o) {
                    const float far = glm::distance(o.at, at);
                    if (far < nearest) nearest = far, next = &o;
                    return true;
                });
                if (!next) return;
                next->volume += c.beads;
                next->grown = true;
                size(*next);
                c.beads = 0;
                return;
            }
            volume = 0;
        }
        // It takes in the fine ones under it.
        const float gathers = c.beads * std::clamp(3.f * mine * mine / (cell * cell), volume > 0 ? 0.f : .8f, 1.f);
        c.beads -= gathers;
        spawn(at, volume + gathers);
    }

    // Lay the fan down in the same 120 Hz steps as the rubber. Count only water that actually hits glass.
    // Outside the seal or in the lee of the blade it goes straight past.
    bool landSpray() {
        bool fed = false;
        for (auto& jet : m_jets) {
            jet.delay -= tick;
            if (jet.delay >= 0) continue;
            const float s = std::min(-jet.delay / jet.duration, 1.f);
            const float t = std::max((-jet.delay - tick) / jet.duration, 0.f);
            const P centre = glm::mix(jet.foot, jet.tip, .5f * (t + s));
            const P r = jet.radius * (1.15f - .275f * (t + s));
            // Separate beads get ahead of the lip and fly past it on either side.
            const float number = jet.drops * (s - t);
            for (int k = int(number + chance()); k > 0; --k) {
                const P at = centre + r * P(chance() + chance() - 1.f, chance() + chance() - .85f) * 2.8f;
                if (!inside(at)) continue;
                const float d = chance();
                const float v = (.5f + 32.f * d * d * d) * closes(index(column(at.x), row(at.y)));
                if (v <= 0.f) continue;
                m_landed += v;
                put(at, v, 1.4f);
            }
            if (jet.mm <= 0) continue;
            // Integrate a parabolic cap over the whole passage through a cell. On a fast crest even at
            // 120 Hz a sequence of footprints left regular scallops in the glass.
            const P half = .5f * (s - t) * (jet.tip - jet.foot);
            const float reach = glm::length(half / r);
            if (reach <= 1e-5f) continue;
            const P way = (half / r) / reach, side(way.y, -way.x), span = r + glm::abs(half);
            const int last = column(centre.x + span.x), top = row(centre.y + span.y);
            const P inv = 1.f / r;
            double added = 0;
            for (int y = row(centre.y - span.y); y <= top; ++y)
                for (int x = column(centre.x - span.x); x <= last; ++x) {
                    const auto i = index(x, y);
                    if (!m_inside[i]) continue;
                    const P p = middle(x, y), q = (p - centre) * inv;
                    const float along = glm::dot(q, way), across = glm::dot(q, side);
                    const float edge = 1.f - across * across;
                    if (edge <= 0.f) continue;
                    const float limit = std::sqrt(edge);
                    const float a = std::max(-limit, along - reach), b = std::min(limit, along + reach);
                    if (a >= b) continue;
                    const float area = .75f * (b - a) * (edge - (a * a + a * b + b * b) / 3.f);
                    const float ripples = patch(p * P(18.f, 10.f)) + .55f * patch(p * P(55.f, 24.f));
                    const float h = jet.mm * std::max(area, 0.f) * (1.f + .55f * ripples) * closes(i);
                    auto& c = m_cells[i];
                    c.film += h;
                    added += h;
                    m_sheet = std::max(m_sheet, c.film);
                }
            m_landed += added * kCell;
            fed |= added > 0;
        }
        std::erase_if(m_jets, [](const Jet& jet) { return jet.delay <= -jet.duration; });
        return fed;
    }

    void fall(const Air& air) {
        const float pane = m_area * 1e6f; // mm²
        const bool hit = incoming() && landSpray();
        if (hit) m_brokenSea = true;
        // A sea that comes over at once is no longer drops. It stands on the glass as a sheet and runs off.
        const float wave = std::max(air.spray - .05f, 0.f) * tick;
        if (wave > 0) {
            m_brokenSea = false;
            double cells = 0;
            m_wiped.resize(m_cells.size(), -10.f);
            for (std::size_t i = 0; i < m_cells.size(); ++i)
                if (m_inside[i]) {
                    float takes = closes(i);
                    if (air.field)
                        takes *=
                            air.field->mixed(middle(int(i) % m_columns, int(i) / m_columns), &Air::Field::Push::spray);
                    m_cells[i].film += wave * takes;
                    cells += takes;
                }
            m_landed += double(wave) * kCell * cells;
            m_sheet += wave;
        }
        const auto shower = [&](float& owed, float rate, float fine, float coarse_, float largest, auto&& where) {
            owed += rate * tick * pane;
            for (int i = 0; owed > 0 && i < 400; ++i) {
                // Many small ones to a large one, as rain falls (Marshall and Palmer).
                const float across = std::min(fine - coarse_ * std::log(1.f - .999f * chance()), largest);
                const float volume = .5236f * across * across * across;
                owed -= volume;
                m_landed += volume;
                P at;
                // In the wind of a flight most of a drop bursts on the glass and is gone with the air (an estimate).
                if (where(at) && !(air.thins > 0.f && chance() < .85f * air.thins * air.thins))
                    put(at, volume, 1.5f);
                else
                    m_drained += volume;
            }
        };
        // The gusts throw it a hand's breadth up and down at that edge (an estimate).
        shower(m_owedRain, air.rain, .5f, .62f, 4.6f, [&](P& at) {
            at = anywhere();
            if (air.field && chance() > air.field->mixed(at, &Air::Field::Push::rain)) return false;
            return air.under > m_high.y + .1f || at.y < air.under + .2f * (chance() - .5f);
        });
        shower(m_owedSpray, std::min(air.spray, .05f), .3f, .45f, 5.f, [&](P& at) {
            at = anywhere();
            return !air.field || chance() <= air.field->mixed(at, &Air::Field::Push::spray);
        });
        if (air.runoff > 0) drip(air.runoff);
        if (m_sheet > 0)
            drain(wave > 0 || hit);
        else
            m_ran = {};
    }

    // What a roof sheds comes over the upper edge in portions, here more and there less, and never twice at the same
    // spot: water that kept running from one place stood on the glass like a wire. The portions and the places, about
    // one to 19 cm, are estimates.
    void drip(float runoff) {
        const float lanes = float(m_owedRunoff.size());
        for (std::size_t k = 0; k < m_owedRunoff.size(); ++k) {
            const float own = patch(P(float(k) * 7.3f + .37f, .61f)),
                        pulse = patch(P(float(k) * 3.1f + .5f, m_time * .7f));
            float& owed = m_owedRunoff[k];
            owed += runoff * tick * std::max(1.f + .6f * own + 1.3f * pulse, 0.f);
            if (owed < 0) continue;
            const float portion = 18.f + 60.f * chance() * chance(); // mm³
            owed -= portion;
            P at(glm::mix(m_low.x, m_high.x, (float(k) + .5f + 1.1f * (chance() - .5f)) / lanes),
                 m_high.y - .5f * cell);
            while (at.y > m_low.y && !inside(at)) at.y -= cell;
            m_landed += portion;
            if (inside(at))
                put(at, portion);
            else
                m_drained += portion;
        }
    }

    // The strip behind a blade closes slowly while a sea still pours over it: the rubber and the air it drags along
    // throw the water aside for a moment (the times are estimates). 0 right behind the blade, 1 where the glass takes
    // it all.
    float closes(std::size_t i) const {
        return m_wiped.empty() ? 1.f : glm::smoothstep(.15f, .85f, m_time - m_wiped[i]);
    }

    // A sea runs off by itself, wiper or not. A film moves with the square of its thickness (Nusselt), so it thins from
    // the end that the water comes from. Thinner than a third of a millimetre it no longer covers the glass: it tears
    // into strips along its way, and they run dry into a few streams and drops. Waves on the film make it faster than a
    // smooth one (an estimate), and where it tears is one too.
    //
    // Eight cells go through each line of it at once. So it keeps a grid of its own, in whole blocks with a rim of one
    // cell around them, and what flows into the rim is gone without a question.
    void drain(bool fed) {
        static constexpr int block = 8, steps = 3; // cells that share a direction, steps to a tick
        const int across = (m_columns + block - 1) / block, down = (m_rows + block - 1) / block;
        const int wide = across * block + 2;
        const auto padded = [&](int x, int y) { return std::size_t((y + 1) * wide + x + 1); };
        if (m_film.empty()) {
            const std::size_t all = std::size_t(wide * (down * block + 2));
            for (auto* grid : {&m_film, &m_tears, &m_torn, &m_gives, &m_takes}) grid->assign(all, 0.f);
            for (int y = 0; y < m_rows; ++y)
                for (int x = 0; x < m_columns; ++x) m_takes[padded(x, y)] = m_inside[index(x, y)] ? 1.f : 0.f;
        }
        if (m_quiet > 90.f) { // the first sea on this glass
            const P pull = pulls(.5f * (m_low + m_high));
            const P way = pull / std::max(glm::length(pull), 1e-3f), side(way.y, -way.x);
            const P at(chance() * 40.f, chance() * 40.f);
            for (int y = 0; y < m_rows; ++y)
                for (int x = 0; x < m_columns; ++x) {
                    const P q = middle(x, y), p(glm::dot(q, side), glm::dot(q, way));
                    // A burst already has dry gaps between its fingers. Let it open into larger patches.
                    // Fine parallel fingers across its receding edge read as a comb from the helm.
                    m_tears[padded(x, y)] = m_brokenSea
                        ? .285f + .105f * patch(at + p * P(16.f, 4.f)) + .065f * patch(at + p * P(42.f, 13.f))
                        : .30f + .13f * patch(at + p * P(52.f, 5.f)) + .06f * patch(at + p * P(118.f, 17.f));
                }
        }
        m_quiet = fed ? 0.f : m_quiet + tick;
        if (fed) std::fill(m_torn.begin(), m_torn.end(), 0.f);
        const float later = 1.f + 1.1f * m_quiet;
        // It takes along what hangs under it.
        for (auto& d : m_drops) {
            auto& c = m_cells[index(column(d.at.x), row(d.at.y))];
            if (c.film < .3f) continue;
            c.film += (d.volume + d.shed) / kCell;
            d.volume = d.shed = 0;
        }
        for (auto& l : m_links) {
            auto& c = m_cells[index(column(l.at.x), row(l.at.y))];
            if (c.film < .3f || l.volume + l.waits <= 0) continue;
            c.film += (l.volume + l.waits) / kCell;
            l.volume = l.waits = 0;
        }
        // It gets no further than three cells in a tick, so only the blocks that hold some of it and those beside them
        // are looked at.
        m_floods.assign(std::size_t(across * down), 0);
        const auto lines = [&](int b,
                               auto&& f) { // each line of a block: its first cell, how many, and the place in the grid
            const int bx = b % across * block, by = b / across * block, n = std::min(block, m_columns - bx);
            for (int y = by; y < std::min(by + block, m_rows); ++y) f(index(bx, y), n, padded(bx, y));
        };
        for (int b = 0; b < across * down; ++b) {
            float most = 0;
            lines(b, [&](std::size_t from, int n, std::size_t to) {
                for (int k = 0; k < n; ++k) {
                    const float film = m_cells[from + std::size_t(k)].film;
                    m_film[to + std::size_t(k)] = film;
                    most = std::max(most, film);
                }
            });
            if (most <= 0) continue;
            const int bx = b % across, by = b / across;
            for (int y = std::max(by - 1, 0); y <= std::min(by + 1, down - 1); ++y)
                for (int x = std::max(bx - 1, 0); x <= std::min(bx + 1, across - 1); ++x)
                    m_floods[std::size_t(y * across + x)] = 1;
        }
        // Behind a blade, and until all of its strip has closed. Everywhere, or a dry block would keep an old value.
        for (int b = 0; b < across * down && m_time < m_stroke + 1.f; ++b)
            lines(b, [&](std::size_t from, int n, std::size_t to) {
                const float* const wiped = &m_wiped[from];
                const char* const in = &m_inside[from];
                float* const takes = &m_takes[to];
                for (int k = 0; k < n; ++k) {
                    const float t = std::clamp((m_time - wiped[k] - .15f) / .7f, 0.f, 1.f);
                    takes[k] = in[k] ? t * t * (3.f - 2.f * t) : 0.f; // closes()
                }
            });
        m_runs.clear();
        for (int b = 0; b < across * down; ++b) {
            if (!m_floods[std::size_t(b)]) continue;
            const int bx = b % across * block, by = b / across * block;
            const P pull = pulls(middle(std::min(bx + block / 2, m_columns - 1), std::min(by + block / 2, m_rows - 1)));
            const float strong = glm::length(pull);
            const P way = strong > 1e-3f ? pull / strong : P(0, -1);
            m_runs.push_back({.x = bx,
                              .y = by,
                              .dx = way.x > 0 ? 1 : -1,
                              .dy = way.y > 0 ? wide : -wide,
                              .aside = std::abs(way.x) / (std::abs(way.x) + std::abs(way.y)),
                              .rate = .5f * std::max(strong, 4.f) * tick / float(steps) / cell});
        }
        const float tearsAt = fed ? 0.f : later;
        double lost = 0;
        for (int step = 0; step < steps; ++step) {
            for (const auto& [bx, by, dx, dy, aside, rate] : m_runs) {
                float gone = 0;
                for (int y = by; y < by + block; ++y) {
                    // Copies of the line: the compiler sees that nothing else points at them.
                    const std::size_t line = padded(bx, y);
                    float film[block], torn[block], tearing[block], out[block], fresh[block];
                    std::copy_n(&m_film[line], block, film);
                    std::copy_n(&m_torn[line], block, torn);
                    std::copy_n(&m_tears[line], block, tearing);
                    for (int k = 0; k < block; ++k) torn[k] = film[k] > .3f ? 0.f : torn[k];
                    for (int k = 0; k < block; ++k) tearing[k] = film[k] < tearing[k] * tearsAt ? 1.f : 0.f;
                    for (int k = 0; k < block; ++k) fresh[k] = film[k] * (tearing[k] - torn[k]);
                    if (*std::max_element(fresh, fresh + block) > 0)
                        for (int k = 0; k < block; ++k) {
                            if (fresh[k] <= 0) continue;
                            // A little stays where it tears.
                            torn[k] = 1;
                            const float luck = chance();
                            const float stays = std::min(film[k], luck < .010f ? .3f : luck < .024f ? .08f : .005f);
                            film[k] -= stays;
                            // Mostly it only wets the place.
                            if (auto& c = m_cells[index(bx + k, y)];
                                stays <= .005f && c.beads + stays * kCell < cellHolds) {
                                c.beads += stays * kCell;
                                continue;
                            }
                            m_landed -= stays * kCell; // lands again
                            settle(middle(bx + k, y) + cell * P(chance() - .5f, chance() - .5f), stays * kCell);
                        }
                    // What a cell hands on may not grow faster than what it holds, or every other cell runs full and
                    // empty and the view shows a grid.
                    for (int k = 0; k < block; ++k) {
                        const float quick = rate * film[k] * film[k];
                        out[k] = .85f * film[k] * std::max(quick / (1.f + quick), tearing[k]);
                    }
                    for (int k = 0; k < block; ++k) film[k] -= out[k];
                    for (int k = 0; k < block; ++k) gone += out[k];
                    std::copy_n(film, block, &m_film[line]);
                    std::copy_n(torn, block, &m_torn[line]);
                    float* const gives = &m_gives[line];
                    for (int k = 0; k < block; ++k) gives[k + dx] += out[k] * aside;
                    for (int k = 0; k < block; ++k) gives[k + dy] += out[k] * (1.f - aside);
                }
                lost += gone;
            }
            for (const auto& r : m_runs) {
                float stays = 0;
                for (int y = r.y; y < r.y + block; ++y) {
                    const std::size_t line = padded(r.x, y);
                    float *const film = &m_film[line], *const gives = &m_gives[line];
                    const float* const takes = &m_takes[line];
                    for (int k = 0; k < block; ++k) {
                        const float gets = gives[k] * takes[k];
                        film[k] += gets;
                        stays += gets;
                        gives[k] = 0;
                    }
                }
                lost -= stays;
            }
        }
        m_sheet = 0;
        for (int b = 0; b < across * down; ++b)
            if (m_floods[std::size_t(b)])
                lines(b, [&](std::size_t to, int n, std::size_t from) {
                    const float* const film = &m_film[from];
                    Cell* const cells = &m_cells[to];
                    float most = 0, breath = 0;
                    for (int k = 0; k < n; ++k) {
                        const float keeps = film[k] < 1.5e-3f ? 0.f : film[k]; // the rest is no thicker than breath
                        breath += film[k] - keeps;
                        most = std::max(most, keeps);
                        cells[k].film = keeps;
                    }
                    lost += breath;
                    m_sheet = std::max(m_sheet, most);
                });
        m_drained += lost * kCell;
        if (m_sheet <= 0) m_quiet = 100.f;
        // Its folds run where weight and wind pull it, at some metre a second.
        const P pull = pulls(.5f * (m_low + m_high));
        m_ran += pull * (tick * std::min(3.2f / std::max(glm::length(pull), 1e-3f), .22f));
    }
    void settle(P at, float volume) {
        m_landed += volume;
        if (inside(at))
            put(at, volume);
        else
            m_drained += volume;
    }

    // m/s² that the wind gives a stream of a square millimetre.
    static P drag2(P wind) { return wind * (airy * airy * glm::length(wind) * .6f * 1e-4f * 1.83f * 1e3f); }

    // m/s² there, of the air as well.
    P pulls(P p) const { return m_air.pullAt(p) + drag2(m_air.at(p)); }

    void advance(const Air& air) {
        sort();
        fall(air);
        ++m_turn;
        m_time += tick;
        // The air tumbles along the glass, so what it holds up trembles.
        const float middle = glm::length(air.at(.5f * (m_low + m_high)));
        const float tumbles = 1.f + .16f * std::sin(9.1f * m_time) + .11f * std::sin(23.7f * m_time + 1.3f);
        m_air = air;
        const float dries = air.dries * (.00625f + .0009f * middle) * tick;
        run(air, tumbles * airy * airy * .6f * 1e-4f);
        // What lands shakes loose what hangs there (an estimate).
        const float shaken = 1.f - .4f * std::min((air.rain + air.spray) / .008f, 1.f);
        const std::size_t count = m_drops.size(); // the beads of a trail come after them
        for (std::size_t i = 0; i < count; ++i) {
            if (m_drops[i].volume <= 0) continue;
            if (m_drops[i].feeds >= 0) {
                auto& from = m_links[std::size_t(m_drops[i].feeds)];
                if (from.waits > 0) {
                    m_drops[i].volume += from.waits;
                    m_drops[i].grown = true;
                    from.waits = 0;
                    size(m_drops[i]);
                }
            }
            if ((i + m_turn) % slow == 0) {
                auto& o = m_drops[i];
                const float loss = std::min(o.volume, float(slow) * dries * o.r);
                o.volume -= loss;
                m_dried += loss;
                size(o);
            }
            const Drop& still = m_drops[i];
            const bool runs = still.way != P(0);
            // Weight, and the wind on the front of a cap. Newton.
            const P wind = air.at(still.at);
            const float gust = glm::length(wind);
            // A small one stands in the slower air next to the glass.
            const float reaches = std::min(.55f + .15f * still.r, 1.f) * tumbles * airy * airy;
            const P force = air.pullAt(still.at) * (still.volume * 1e-6f) +
                            wind * (gust * reaches * .6f * .49f * 1e-6f * still.r * still.r);
            float hold = tension * 2e-3f * still.r * clings * still.grip * (runs ? .72f : 1.f);
            const float strong2 = glm::dot(force, force);
            if (!runs && !still.grown && strong2 < .06f * hold * hold) continue;
            // Fast air makes a drop quiver, and it lets go sooner. Its weight does that, so a small one hardly feels it
            // and stays where it is (estimates).
            const float heavy = glm::smoothstep(.8f, 2.6f, still.r);
            hold *= glm::mix(1.f, shaken * (1.f - .35f * glm::smoothstep(6.f, 20.f, gust)), heavy);
            hold *= (still.feeds >= 0 ? .7f : 1.f) * (1.f + .6f * std::max(1.1f - still.r, 0.f));
            const float wet = m_cells[index(column(still.at.x), row(still.at.y))].wet;
            hold *= glm::mix(1.f, glm::mix(.85f, .62f, heavy), wet);
            // Spread out it has a low edge that hardly holds. The smallest hide in the slow air at the glass (an estimate).
            hold *= 1.f - .5f * air.thins * glm::smoothstep(.5f, 1.3f, still.r);
            if (!runs && !still.grown && strong2 < hold * hold) continue;
            move(i, force, std::sqrt(strong2), hold, gust);
        }
        std::erase_if(m_drops, [&](const Drop& d) {
            if (d.volume > .04f) return false;
            if (d.feeds >= 0) m_links[std::size_t(d.feeds)].headed = false;
            if (d.volume + d.shed > 0) m_cells[index(column(d.at.x), row(d.at.y))].beads += d.volume + d.shed;
            return true;
        });
        if (m_turn % slow != 0) return;
        thin(dries);
        const float blown = 1.f - std::exp(-tick * slow * air.thins / 5.f); // an estimate
        const float forget = std::exp(-tick * slow / 2.5f), clears = std::exp(-tick * slow / .55f);
        for (auto& c : m_cells) {
            c.wet *= forget;
            c.smear *= clears;
            const float loss = std::min(c.beads, slow * dries * .55f);
            c.beads -= loss;
            m_dried += loss;
            if (air.thins > 0.f) {
                const float off = c.beads * blown;
                c.beads -= off;
                m_drained += off;
            }
        }
    }
    // The streams run on. push: N on a metre of a stream one millimetre wide to each side, in air of a metre a second.
    void run(const Air& air, float push) {
        const std::size_t count = m_links.size();
        m_flow.assign(count, 0.f);
        m_broken.clear();
        static const float keeps = std::exp(-tick / 1.6f), holds_ = std::exp(-tick / 5.f); // estimates
        for (std::size_t i = 0; i < count; ++i) {
            Link& l = m_links[i];
            if (l.volume <= 0) continue;
            if (l.next >= 0) {
                const P to = m_links[std::size_t(l.next)].at - l.at;
                const float far = glm::length(to);
                if (far > 1e-5f) l.way = to / far;
            }
            const float section = l.volume / (1e3f * link), full = halfWidth(l.volume); // mm², m
            // Where a blade has just rubbed, the water lies flatter still.
            l.wide = std::max(full * (l.rim ? 1.45f : 1.f), l.wide * (l.rim ? holds_ : keeps));
            const P wind = air.at(l.at);
            const P weight = air.pullAt(l.at) * (1e-3f * section),
                    blown = wind * (glm::length(wind) * push * 1e3f * l.wide), force = weight + blown; // N/m
            // In the wind of a flight a stream cannot stay as it lies: blown against its way or hard from the side it breaks
            // up into drops, and those run the new way (an estimate of where it lets go).
            const float along = glm::dot(force, l.way), aside = std::abs(force.x * l.way.y - force.y * l.way.x);
            if (air.flies && (along < -.35f * tension * clings || aside > 1.2f * tension * clings) &&
                glm::dot(blown, blown) > glm::dot(weight, weight))
                m_broken.push_back(int(i));
            // A film runs with the square of its height, so a full stream runs fast and a thin one hardly.
            const float flat = full / std::max(l.wide, 1e-6f);
            const float speed = std::clamp(48.f * along * flat * flat, 0.f, 1.2f);
            l.runs += (speed - l.runs) * .02f;
            // No more than a third in a tick, and its surface pulls it level. With more of either, full and empty
            // pieces take turns.
            m_flow[i] = std::max(l.volume - .15f, 0.f) * std::min(speed * tick / link, .33f);
            if (l.next >= 0) {
                const Link& to = m_links[std::size_t(l.next)];
                const float level = .15f * (l.volume - to.volume);
                m_flow[i] +=
                    to.seed == l.seed ? level : std::max(level, 0.f); // many may run into one and none draws from it
            }
            // Across its way the edge holds it, but not everywhere as well. There it breaks out and runs down a new way.
            // Along the side of a wiped field the glass is dry on one hand: there the water keeps to its line.
            const bool weak =
                l.rim != 1 && (patch(l.at * 15.f + 11.f) > (l.rim ? .5f : .72f) || (section > 8.f && chance() < .01f));
            if (weak && aside > (l.rim ? .6f : .85f) * tension * clings && !l.headed && l.volume > startsAt &&
                m_drops.size() < most) {
                const float part = .7f * l.volume;
                l.volume -= part;
                m_flow[i] = 0;
                l.next = none;
                begin(int(i), part);
            }
        }
        for (std::size_t i = 0; i < count; ++i) {
            const float out = m_flow[i];
            if (out == 0) continue;
            Link& l = m_links[i];
            l.volume -= out;
            if (l.next >= 0)
                m_links[std::size_t(l.next)].volume += out;
            else if (l.next == over)
                m_drained += out;
            else
                l.waits += out;
            if (l.next == none && !l.headed && l.waits > startsAt && m_drops.size() < most) {
                const float part = l.waits;
                l.waits = 0;
                begin(int(i), part);
            }
        }
        for (const int i : m_broken) {
            Link& l = m_links[std::size_t(i)];
            if (l.volume <= 0 || m_drops.size() >= most) continue;
            spawn(l.at, l.volume + l.waits);
            l.volume = l.waits = 0;
        }
    }
    // A drop that runs on from the end of a stream.
    void begin(int from, float volume) {
        auto& l = m_links[std::size_t(from)];
        l.headed = true;
        const P at = l.at + l.way * .001f;
        spawn(inside(at) ? at : l.at, volume);
        m_drops.back().feeds = from;
        m_drops.back().seed = l.seed;
    }
    // What has run dry breaks up into beads.
    void thin(float dries) {
        m_moved.resize(m_links.size());
        std::size_t n = 0;
        for (std::size_t i = 0; i < m_links.size(); ++i) {
            Link& l = m_links[i];
            const float loss = std::min(l.volume, slow * dries * .8f);
            l.volume -= loss;
            m_dried += loss;
            m_cells[index(column(l.at.x), row(l.at.y))].wet = 1;
            const bool stays =
                l.volume > (l.rim ? .3f : parts * glm::mix(3.f, 1.f, glm::smoothstep(.01f, .06f, l.runs))) || l.headed;
            if (!stays) m_cells[index(column(l.at.x), row(l.at.y))].beads += l.volume + l.waits;
            m_moved[i] = stays ? int(n) : none;
            if (stays) m_links[n++] = l;
        }
        if (n == m_links.size()) return;
        m_links.resize(n);
        for (auto& l : m_links)
            if (l.next >= 0) l.next = m_moved[std::size_t(l.next)];
        for (auto& d : m_drops)
            if (d.feeds >= 0) d.feeds = m_moved[std::size_t(d.feeds)];
        if (m_arc >= 0) m_arc = m_moved[std::size_t(m_arc)];
        sort();
    }
    void move(std::size_t i, P force, float strong, float hold, float gust) {
        Drop d = m_drops[i]; // beads of its trail may move the list
        d.grown = false;
        P goal(0);
        if (strong > hold) {
            // It trembles from speck to speck and wanders a little. The wide bends belong to the glass, so that
            // neighbours take them side by side. With bends of its own for each drop the streams met every few
            // centimetres, like the arms of a delta.
            const float loose = std::min(1.f, hold / strong);
            const float turn = .50f * patch(d.at * 140.f + 31.f) * loose + .36f * patch(d.at * 13.f + 5.f) +
                               .16f * patch(d.at * 29.f + float(d.seed & 1023u)) * (.4f + .6f * loose);
            const P way = force / strong;
            goal = P(way.x * std::cos(turn) - way.y * std::sin(turn), way.x * std::sin(turn) + way.y * std::cos(turn)) *
                   std::min((strong - hold) / (150e-6f * d.r), m_air.fastest);
        }
        d.way += (goal - d.way) * (strong > hold ? .212f : .5f); // in 35 and 12 ms
        if (goal == P(0) && glm::dot(d.way, d.way) < 4e-6f) d.way = P(0);
        const float ran = glm::length(d.way) * tick;
        d.tail = std::max(0.f, d.tail + ran - (d.tail * 6.f + .004f) * tick);
        if (ran > 0) {
            d.at += d.way * tick;
            if (!inside(d.at)) {
                m_drained += d.volume + d.shed;
                leads(m_drops[i], over);
                m_drops[i].volume = m_drops[i].shed = 0;
                return;
            }
            auto& now = m_cells[index(column(d.at.x), row(d.at.y))];
            now.wet = 1.f;
            const float takes = now.beads * std::min(1.f, 2.4e-3f * d.r * ran / (cell * cell));
            now.beads -= takes;
            // In fast air it runs with a short tail. Only the largest draw streams there.
            const float more = 1.f + 5.f * glm::smoothstep(8.f, 18.f, gust);
            const bool draws =
                (d.feeds >= 0 ? d.volume > endsAt * more : d.volume > startsAt * more && d.tail > .012f) &&
                m_links.size() < links;
            if (!draws && d.feeds >= 0) {
                m_links[std::size_t(d.feeds)].headed = false;
                d.feeds = -1;
            }
            // Behind a small one a thin film stays and draws together into beads, behind a large one a stream.
            const float sheds =
                std::min(.5f * d.volume, draws ? .08f * d.r * ran * 1e3f : 2.f * d.r * .030f * ran * 1e3f);
            d.volume += takes - sheds;
            // In the wind of a flight the film behind it is blown off before it draws together into beads.
            const float off = .9f * m_air.thins * sheds;
            m_drained += off;
            d.shed += sheds - off;
            d.gap = draws ? std::min(d.gap, link) - ran : d.gap - ran;
            if (draws && d.gap <= 0) {
                const int to = lay(d.at, d.way / std::max(glm::length(d.way), 1e-4f), d.shed, d.seed);
                if (d.feeds >= 0) {
                    auto& from = m_links[std::size_t(d.feeds)];
                    from.next = to;
                    from.headed = false;
                }
                m_links[std::size_t(to)].headed = true;
                d.feeds = to;
                d.shed = 0;
                d.gap = link;
            } else if (d.gap <= 0) {
                const P back = d.at - d.way * (1.3e-3f * d.r / std::max(glm::length(d.way), 1e-4f));
                if (d.shed >= .35f && m_drops.size() < most) {
                    spawn(inside(back) ? back : d.at, d.shed);
                    m_drops.back().grown = false;
                } else
                    now.beads += d.shed;
                d.shed = 0;
                d.gap = .005f + .012f * chance();
            }
            size(d);
        }
        // What touches runs together, the smaller into the larger.
        m_drops[i] = d;
        auto& mine = m_drops[i];
        if (const int k = stream(d.at, .9e-3f * d.r, d.seed); k >= 0 && !comesTo(k, d.feeds)) {
            m_links[std::size_t(k)].volume += mine.volume + mine.shed;
            leads(mine, k);
            mine.volume = mine.shed = 0;
            return;
        }
        around(d.at, [&](Drop& o) {
            if (&o == &mine) return true;
            const float touch = .82e-3f * (mine.r + o.r);
            const P to = o.at - mine.at;
            // Its own trail lies behind it.
            if (glm::dot(to, to) > touch * touch || (o.volume < .5f * mine.volume && glm::dot(to, mine.way) < 0))
                return true;
            if (o.volume > mine.volume) {
                join(o, mine);
                return false;
            }
            join(mine, o);
            return true;
        });
    }

    void sweep(const Edge& now) {
        const Edge was = m_edge;
        const P along = now.high - now.low;
        const float length = glm::length(along);
        if (length < .01f) return;
        const P e = along / length, n(e.y, -e.x); // n: to starboard of a blade that stands upright
        const float moved = glm::dot(now.low - was.low, n);
        const int side = moved > 2e-6f ? 1 : moved < -2e-6f ? -1 : 0;
        if (m_side != 0 && side != m_side) {
            sort();
            release(was, e, n, length);
            m_arc = none;
        }
        m_edge = now;
        m_side = side;
        if (side != 0) m_stroke = m_time;
        if (side == 0) return;
        const float width = std::abs(moved);
        // Where the blade met this place, as metres along the rubber. Below 0: it has not.
        const auto met = [&](P p, float reach) {
            const float behind = float(side) * glm::dot(now.low - p, n);
            if (behind < -reach || behind > width) return -1.f;
            const float s = glm::dot(p - glm::mix(now.low, was.low, std::clamp(behind / width, 0.f, 1.f)), e);
            return s >= 0 && s <= length ? s : -1.f;
        };
        const auto bin = [&](float s) { return std::size_t(std::min(int(s / length * bins), bins - 1)); };
        const auto carry = [&](float s, float volume) { m_carried[bin(s)] += volume; };
        std::erase_if(m_drops, [&](const Drop& d) {
            const float s = met(d.at, .6f * radius(d.volume));
            if (s < 0) return false;
            carry(s, d.volume + d.shed);
            if (d.feeds >= 0) m_links[std::size_t(d.feeds)].headed = false;
            return true;
        });
        for (auto& l : m_links) {
            if (l.volume + l.waits <= 0) continue;
            const float s = met(l.at, l.rim ? 0.f : .5f * l.wide);
            if (s < 0) continue;
            carry(s, l.volume + l.waits);
            l.volume = l.waits = 0; // thin() takes it out of its stream
        }
        const P a = glm::min(glm::min(now.low, now.high), glm::min(was.low, was.high)),
                b = glm::max(glm::max(now.low, now.high), glm::max(was.low, was.high));
        for (int y = row(a.y); y <= row(b.y); ++y)
            for (int x = column(a.x); x <= column(b.x); ++x) {
                const float s = met(middle(x, y), 0);
                if (s < 0) continue;
                auto& c = m_cells[index(x, y)];
                auto& held = m_carried[bin(s)];
                held += c.beads;
                if (c.film > 0) {
                    const float all = c.film * kCell;
                    const float part = std::min(all, std::max(pushes - held, 0.f));
                    held += part;
                    m_drained += all - part;
                }
                // Only water gathered by this part of the rubber can leave a track.
                c = {.smear = glm::smoothstep(0.f, cellHolds, held)};
                if (!m_wiped.empty()) m_wiped[index(x, y)] = m_time;
            }
        // The water in front of it runs down along the rubber and leaves it at the foot.
        const float runs = std::min(1.f, .45f * tick * bins / length);
        const float out = m_carried[0] * runs;
        for (int i = 0; i + 1 < bins; ++i)
            m_carried[std::size_t(i)] += runs * (m_carried[std::size_t(i + 1)] - m_carried[std::size_t(i)]);
        m_carried[bins - 1] *= 1.f - runs;
        m_foot += out;
        trace(now.low - e * .0035f, float(side) * n);
    }
    // The foot of the blade draws the lower edge of what it wipes.
    void trace(P at, P way) {
        const P from = m_arc >= 0 ? m_links[std::size_t(m_arc)].at : at;
        const float far = glm::distance(from, at);
        if (m_arc >= 0 && far < link) return;
        const int count = m_arc >= 0 ? std::min(int(far / link), 24) : 1;
        if (m_foot < .3f * float(count) || m_links.size() + std::size_t(count) >= links) {
            m_arc = none;
            return;
        }
        if (m_arc < 0) m_arcSeed = bits();
        sort();
        const float part = m_foot / float(count);
        m_foot = 0;
        for (int i = 1; i <= count; ++i) {
            P p = glm::mix(from, at, float(i) / float(count));
            p.y -= .0014f * (1.f + patch(P(p.x * 45.f, 3.f)));
            if (!inside(p)) {
                m_drained += part;
                m_arc = none;
                continue;
            }
            if (const int k = stream(p, .005f, m_arcSeed); k >= 0) { // from the stroke before
                m_links[std::size_t(k)].volume += part;
                m_arc = k;
                continue;
            }
            const int to = lay(p, way, part, m_arcSeed);
            m_links[std::size_t(to)].rim = 2;
            if (m_arc >= 0 && m_links[std::size_t(m_arc)].next == none && !m_links[std::size_t(m_arc)].headed) {
                // It runs downhill along the edge, whichever way the blade went.
                const bool on = glm::dot(pulls(p), p - m_links[std::size_t(m_arc)].at) > 0;
                m_links[std::size_t(on ? m_arc : to)].next = on ? to : m_arc;
            }
            m_arc = to;
        }
    }
    void leave(P at, float volume) {
        if (volume <= 0) return;
        if (!inside(at)) {
            m_drained += volume;
            return;
        }
        put(at, volume);
    }
    // It turns round or stops: the water it has pushed stays there as a stream along the wiped edge.
    void release(const Edge& at, P e, P n, float length) {
        const int count = std::max(int(length / link), 1);
        const auto there = [&](const Link& l) { // m along the blade, below 0: not in front of it
            const P to = l.at - at.low;
            const float s = glm::dot(to, e), ahead = float(m_side) * glm::dot(to, n);
            return l.volume > 0 && s <= length && ahead > -.002f && ahead < .015f ? s : -1.f;
        };
        const auto brings = [&](float s) {
            const float share = s / length, bin = share * float(bins) - .5f;
            const int k = std::clamp(int(bin), 0, bins - 2);
            return std::max(glm::mix(m_carried[std::size_t(k)], m_carried[std::size_t(k + 1)],
                                     std::clamp(bin - float(k), 0.f, 1.f)),
                            .02f);
        };
        float all = m_foot;
        for (float v : m_carried) all += v;
        // The stream from the stroke before still stands there: it takes the water in and swells.
        int stand = 0;
        float shares = 0;
        for (const auto& l : m_links)
            if (const float s = l.rim == 1 ? there(l) : -1.f; s >= 0) ++stand, shares += brings(s);
        if (stand > count * 3 / 4) {
            for (auto& l : m_links)
                if (const float s = l.rim == 1 ? there(l) : -1.f; s >= 0) l.volume += all * brings(s) / shares;
            m_carried = {};
            m_foot = 0;
            return;
        }
        // Whatever else is there runs together with it.
        for (auto& l : m_links) {
            const float s = there(l);
            if (s < 0) continue;
            m_carried[std::size_t(std::min(int(s / length * bins), bins - 1))] += l.volume + l.waits;
            all += l.volume + l.waits;
            l.volume = l.waits = 0;
        }
        if (all > .6f * float(count) && m_links.size() + std::size_t(count) < links) {
            // From the end that the water comes from. The blade has shaken a little, so it is no ruled line.
            const bool up = glm::dot(pulls(.5f * (at.low + at.high)), e) > 0;
            const std::uint32_t seed = bits();
            int last = none;
            for (int i = 0; i < count; ++i) {
                const float share = (float(up ? i : count - 1 - i) + .5f) / float(count);
                const P p = at.low + e * (share * length) +
                            n * (float(m_side) * (.0065f + .0030f * patch(P(share * 6.f, m_time)) +
                                                  .0010f * patch(P(share * 21.f, m_time))));
                const float v = std::max(brings(share * length), .3f);
                m_flow.resize(std::size_t(count));
                m_flow[std::size_t(i)] = v;
                if (!inside(p)) {
                    m_flow[std::size_t(i)] = 0;
                    continue;
                }
                const int to = lay(p, up ? e : -e, v, seed);
                m_links[std::size_t(to)].rim = 1;
                if (last >= 0) m_links[std::size_t(last)].next = to;
                last = to;
            }
            // Between the bins it has only been spread, so the sum is put right.
            float laid = 0;
            for (int i = 0; i < count; ++i) laid += m_flow[std::size_t(i)];
            if (laid > 0) {
                for (auto& l : m_links)
                    if (l.seed == seed) l.volume *= all / laid, l.wide = halfWidth(l.volume);
            } else
                m_drained += all;
        } else {
            for (int i = 0; i < bins; ++i) {
                const float s = (float(i) + .15f + .7f * chance()) / bins * length;
                leave(at.low + e * s + n * (float(m_side) * (.0025f + .004f * chance())), m_carried[std::size_t(i)]);
            }
            leave(at.low - .004f * e, m_foot);
        }
        m_carried = {};
        m_foot = 0;
    }
};

} // namespace demo
