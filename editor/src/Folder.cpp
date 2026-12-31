#include "Folder.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <ctime>
#include <format>

namespace editor {
using quench::Error;
using quench::Result;
namespace fs = std::filesystem;

namespace {
constexpr std::size_t kLongest = 100; // bytes: room for a stamp and an ending in a file name
std::string timeOf(std::time_t t, const char* format) {
    std::tm local{};
#ifdef _WIN32
    localtime_s(&local, &t);
#else
    localtime_r(&t, &local);
#endif
    char text[48];
    std::strftime(text, sizeof text, format, &local);
    return text;
}
std::string writtenAt(const std::string& file) {
    std::error_code error;
    const auto at = fs::last_write_time(file, error);
    if (error) return "an unknown time";
    // Not every library converts between the two clocks yet.
    const auto ago = std::chrono::duration_cast<std::chrono::system_clock::duration>(fs::file_time_type::clock::now() - at);
    return timeOf(std::chrono::system_clock::to_time_t(std::chrono::system_clock::now() - ago), "%d %B %Y, %H:%M");
}
} // namespace

std::string stamp() { return timeOf(std::chrono::system_clock::to_time_t(std::chrono::system_clock::now()), "%Y-%m-%d %H-%M-%S"); }

Folder::Folder(Path root) : m_root(std::move(root)) {
    std::error_code error;
    fs::create_directories(m_root / "autosave", error);
}

std::string Folder::path(const std::string& name) const { return (m_root / (name + ".baymap")).string(); }
std::string Folder::kept(const std::string& name) const { return (m_root / "autosave" / (name + ".baymap")).string(); }
std::string Folder::version(const std::string& name, int k) const { return (m_root / "backup" / std::format("{}.{}.baymap", name, k)).string(); }

std::vector<std::string> Folder::maps() const {
    std::vector<std::string> found;
    std::error_code error;
    for (const auto& entry : fs::directory_iterator(m_root, error))
        if (entry.path().extension() == ".baymap") found.push_back(entry.path().stem().string());
    std::ranges::sort(found);
    return found;
}

std::string Folder::complaint(std::string_view name) {
    if (name.empty()) return "The map needs a name";
    if (name.size() > kLongest) return std::format("This name is too long. It may have {} letters, or {} in Cyrillic", kLongest, kLongest / 2);
    const bool good = name.front() != ' ' && name.back() != ' ' &&
                      std::ranges::all_of(name, [](unsigned char c) { return std::isalnum(c) || c == ' ' || c == '-' || c == '_' || c > 127; });
    return good ? "" : "Use letters, digits, spaces and dashes for the name, and no space at its ends";
}

std::string Folder::freeName(const std::string& like) const {
    for (int k = 1;; ++k)
        if (const std::string name = k == 1 ? like : std::format("{} {}", like, k); !has(name)) return name;
}

// The disk decides: on this Mac Draft and draft are one file.
bool Folder::has(const std::string& name) const {
    std::error_code error;
    return !name.empty() && fs::exists(path(name), error);
}
bool Folder::holds(const std::string& name, const std::string& file) const {
    std::error_code error;
    return !file.empty() && fs::equivalent(path(name), file, error) && !error;
}

Result<std::string> Folder::save(const IslandMap& map, const std::string& name) {
    const fs::path to = path(name), draft = path(name) + ".new";
    std::error_code error;
    if (auto r = map.writeFile(draft.string()); !r) {
        fs::remove(draft, error);
        return Error{r.error()};
    }
    std::string remark;
    if (fs::exists(to, error)) {
        const fs::path last = version(name, 1);
        fs::create_directories(m_root / "backup", error);
        if (m_damaged.contains(name)) {
            // A file that nobody can read must not push a good version out.
            fs::rename(to, m_root / "backup" / std::format("{} damaged {}.baymap", name, stamp()), error);
        } else {
            fs::rename(version(name, 2), version(name, 3), error);
            fs::rename(last, version(name, 2), error);
            fs::remove(last, error);
            // A second name for the same file: it takes no room, and the map is never away.
            error.clear();
            fs::create_hard_link(to, last, error);
            if (error) error.clear(), fs::copy_file(to, last, error);
            if (error) remark = "The version before this one could not be kept: " + error.message();
        }
    }
    error.clear();
    fs::rename(draft, to, error);
    if (error) {
        const std::string why = error.message();
        fs::remove(draft, error);
        return Error{"Cannot write " + to.string() + ": " + why};
    }
    m_damaged.erase(name);
    return remark;
}

bool Folder::left(const std::string& name) const {
    std::error_code error;
    const auto draft = fs::last_write_time(kept(name), error);
    if (error) return false;
    const auto saved = fs::last_write_time(path(name), error);
    return !error && draft > saved;
}

std::string Folder::shelve(const std::string& name) {
    std::error_code error;
    if (!fs::exists(kept(name), error)) return {};
    const std::string to = std::format("{} not saved {}.baymap", name, stamp());
    fs::create_directories(m_root / "backup", error);
    fs::rename(kept(name), m_root / "backup" / to, error);
    return error ? std::string() : to;
}

Result<Folder::Opened> Folder::open(const std::string& name) {
    auto map = IslandMap::readFile(path(name));
    if (map) {
        m_damaged.erase(name);
        return Opened{.map = std::move(*map), .name = name};
    }
    const std::string problem = map.error();
    std::error_code error;
    struct Other {
        std::string file, what;
        fs::file_time_type at;
    };
    std::vector<Other> others;
    const auto add = [&](const std::string& file, const char* what) {
        error.clear();
        const auto at = fs::last_write_time(file, error);
        if (!error) others.push_back({file, what, at});
    };
    add(kept(name), "the work that the editor kept by itself on ");
    for (int k = 1; k <= 3; ++k) add(version(name, k), "the version of ");
    std::ranges::stable_sort(others, [](const Other& a, const Other& b) { return a.at > b.at; });
    for (const auto& other : others)
        if (auto old = IslandMap::readFile(other.file)) {
            (*old)->markChanged();
            m_damaged.insert(name);
            return Opened{.map = std::move(*old), .name = name, .changed = true,
                          .trouble = std::format("The map \"{}\" cannot be read: its file is damaged. This is {}{}. Save it to use it from now on. "
                                                 "The damaged file then goes to maps/backup.", name, other.what, writtenAt(other.file))};
        }
    if (fs::exists(path(name), error)) m_damaged.insert(name);
    return Error{problem};
}

Result<Folder::Opened> Folder::openAny(const std::string& name) {
    std::vector<std::string> names = maps();
    // First, under the name as the disk has it: the last map may have been typed with other capitals.
    const auto first = has(name) ? std::ranges::find_if(names, [&](const std::string& one) { return holds(one, path(name)); }) : names.end();
    if (first != names.end()) std::rotate(names.begin(), first, first + 1);
    std::string damaged;
    for (const auto& one : names) {
        auto opened = open(one);
        if (!opened) {
            damaged += std::format("{}\"{}\"", damaged.empty() ? "" : ", ", one);
            continue;
        }
        if (!damaged.empty())
            opened->trouble = std::format("{} cannot be read: the file is damaged, and there is no older version of it. This is the map \"{}\".{}{}", damaged, one,
                                          opened->trouble.empty() ? "" : " ", opened->trouble);
        return opened;
    }
    return Error{damaged.empty() ? std::string() : damaged + " cannot be read: the file is damaged, and there is no older version of it."};
}

} // namespace editor
