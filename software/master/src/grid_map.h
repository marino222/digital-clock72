#pragma once
#include <stdint.h>
#include "mailbox.h"

// Grid position <-> address. Core 1, no hardware, unit-tested on the PC.
//
// The ADDR chain numbers the nodes row by row: address 0 is row 0, pos 0, and
// so on. The orientation decides where row r, pos p sits on the grid:
//
//   rows horizontal:  x = pos,  y = row       (each one mirrored if "last")
//   rows vertical:    x = row,  y = pos
//
// Every row starts at the same edge (the trunk), so a short row leaves grid
// positions without a node at its far end.

namespace grid_map {

constexpr uint8_t NO_NODE = 0xFF;   // addressAt[] of a grid position without a node

struct Map {
    uint8_t nodeCount;                                   // sum of the row lengths
    uint8_t gridIndexOf[protocol::TOTAL_MATRIX_NODES];   // by address, for address < nodeCount
    uint8_t addressAt[mailbox::MAX_GRID];                // by mailbox::gridIndex(), or NO_NODE
};

// Builds both tables. Called by core 1 whenever the settings changed.
// Expects settings that `settings` accepted (grid within MAX_GRID).
Map build(const mailbox::Settings& settings);

}  // namespace grid_map
