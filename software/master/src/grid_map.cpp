#include "grid_map.h"

#include <string.h>

namespace grid_map {

Map build(const mailbox::Settings& s) {
    Map m{};
    memset(m.addressAt, NO_NODE, sizeof(m.addressAt));

    const mailbox::Orientation& o = s.orientation;
    // How far the grid reaches across the rows and along a row.
    const uint8_t rowSpan = o.rowsVertical ? s.gridWidth  : s.gridHeight;
    const uint8_t posSpan = o.rowsVertical ? s.gridHeight : s.gridWidth;

    // The ADDR chain numbers the nodes row by row, the same way.
    uint8_t address = 0;
    for (uint8_t row = 0; row < s.rowCount; row++) {
        for (uint8_t pos = 0; pos < s.rowLengths[row]; pos++) {
            const uint8_t across = o.row0Last ? uint8_t(rowSpan - 1 - row) : row;
            const uint8_t along  = o.pos0Last ? uint8_t(posSpan - 1 - pos) : pos;
            const mailbox::GridPos p = o.rowsVertical ? mailbox::GridPos{across, along}
                                                      : mailbox::GridPos{along, across};
            const uint8_t index = mailbox::gridIndex(s, p);
            if (address >= protocol::TOTAL_MATRIX_NODES || index >= mailbox::MAX_GRID) return m;   // settings prevents this
            m.gridIndexOf[address] = index;
            m.addressAt[index]     = address;
            m.nodeCount = ++address;
        }
    }
    return m;
}

}  // namespace grid_map
