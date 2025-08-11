#ifndef SHELL_H
#define SHELL_H

#include "Position.h"
#include "Direction.h"
#include "Board.h"

namespace UserCommon_206825176_319089256{
class Shell {
public:
    Shell(Position pos, Direction dir);

    void advance(Board& board);  // moves 2 squares per step
    Position getPosition() const;
    Direction getDirection() const;
    bool isActive() const;
    

private:
    Position position;
    Direction direction;
    bool active;
};
}

#endif // SHELL_H