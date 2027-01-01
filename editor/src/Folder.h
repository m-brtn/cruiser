#pragma once

#include "IslandMap.h"

#include <filesystem>
#include <memory>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace editor {

// The folder of maps on the disk: NAME.baymap, three older versions of it in backup, and in autosave the work that the
// editor kept by itself. Nothing in it is ever lost by a failed write.
class Folder {
public:
    using Path = std::filesystem::path;
    explicit Folder(Path root);
    const Path& root() const { return m_root; }
    std::vector<std::string> maps() const;
    std::string path(const std::string& name) const;
    std::string kept(const std::string& name) const; // the work that was not saved
    std::string version(const std::string& name, int k) const; // 1, the last one, to 3

    static std::string complaint(std::string_view name); // what is wrong with a name, empty: nothing
    std::string freeName(const std::string& like) const;
    bool has(const std::string& name) const;
    bool holds(const std::string& name, const std::string& file) const; // the name leads to this very file
    bool taken(const std::string& name, const std::string& own) const { return has(name) && !holds(name, own); }

    // The new file is written before any older one moves. The answer is a remark, empty: all went well.
    quench::Result<std::string> save(const IslandMap& map, const std::string& name);
    // The work that was kept is newer than the map. Set it aside in backup, where it can still be found.
    bool left(const std::string& name) const;
    std::string shelve(const std::string& name);

    struct Opened {
        std::unique_ptr<IslandMap> map;
        std::string name;
        bool changed = false; // from an older version or the kept work, not from the map's own file
        std::string trouble;  // what could not be read and what this is, empty: nothing was wrong
    };
    // A map, or where its file is damaged the newest of what was kept of it.
    quench::Result<Opened> open(const std::string& name);
    // The first that can be read, this one before all others.
    quench::Result<Opened> openAny(const std::string& name);

private:
    Path m_root;
    std::set<std::string> m_damaged;
};

std::string stamp(); // the time now, for the name of a file

} // namespace editor
