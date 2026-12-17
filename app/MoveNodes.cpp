#include "MoveNodes.h"

MoveNodes::MoveNodes(bio::Positions& points, bio::Positions next)
    : current(points), other(std::move(next))
{
}

void MoveNodes::redo()
{
    current.swap(other);
}

void MoveNodes::undo()
{
    current.swap(other);
}
