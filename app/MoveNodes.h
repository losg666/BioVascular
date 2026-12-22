#pragma once
#include "QtCompat.h"
#include "MeshData.h"
#include <QUndoCommand>

class MoveNodes final : public QUndoCommand
{
public:
    MoveNodes(bio::Positions& points, bio::Positions next);
    void redo() override;
    void undo() override;

private:
    bio::Positions& current;
    bio::Positions other;
};
