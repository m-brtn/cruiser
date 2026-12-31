#!/bin/zsh
# Double-click to open the map editor of Great Bay. It builds the editor first when needed.
cd "${0:A:h}/.." || exit 1
cmake --build --preset release --target cruiser_editor || { echo "The editor did not build. The reason is above."; read -k1 "?Press a key"; exit 1; }
exec ./build/release/cruiser_editor
