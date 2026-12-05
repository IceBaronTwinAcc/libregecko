#include "gex/game/gob.h"
#include "gex/game/object.h"
#include "gex/game/collision.h"
#include <cstring>
#include "gex/game/collision_api.h"
#include "gex/game/level_api.h"
#include "gex/game/object_api.h"

// --- stretch_between_child_objects_clid_section ---
// This collision callback forwards both arguments without accessing their layout.
extern "C" {
void stretch_between_child_objects_clid(void *object, unsigned int *collision) {
    CLID_GenericPlat(reinterpret_cast<GXObject *>(object), reinterpret_cast<CollisionEvent *>(collision));
}
}

// --- stretch_between_child_objects_do_it_section ---

extern "C" void stretch_between_child_objects_do_it(GXObject *gob) {
    GXObject *firstWorkObject;
    GXObject *secondWorkObject;
    gob->gob_xold = gob->gob_xpos;
    gob->gob_yold = gob->gob_ypos;
    gob->gob_oldFlags = gob->gob_flags;
    gob->gob_oldGroup = gob->gob_currentFrameGroup;
    gob->gob_oldIndex = gob->gob_currentFrameIndex;
    gob->gob_leftEdge = 0;
    gob->gob_rightEdge = 0;
    gob->gob_topEdge = 0;
    gob->gob_bottomEdge = 0;
    unsigned int flags = gob->gob_flags2;
    gob->gob_flags2 = ((((flags * 2) ^ flags) & 0x200) ^ flags);
    gob->gob_flags2 = (gob->gob_flags2 & 0xfffffeffU);
    firstWorkObject = gob->work_ptr_slot<GXObject>(0);
    secondWorkObject = gob->work_ptr_slot<GXObject>(1);

    if (OBI_CheckRemoveObject(reinterpret_cast<GXObject *>(gob)) == 0) {
        int dx = gob->gob_xpos - gCameraXPosition - 0xa00000;
        int dy = gob->gob_ypos - gCameraYPosition - 0x780000;
        if (firstWorkObject != nullptr) {
            firstWorkObject->gob_xpos = gob->gob_xpos - (dx >> 1);
            firstWorkObject->gob_ypos = gob->gob_ypos - (dy >> 1);
        }
        if (secondWorkObject != nullptr) {
            secondWorkObject->gob_xpos = gob->gob_xpos + dx;
            secondWorkObject->gob_ypos = gob->gob_ypos + dy;
        }
    } else {
        if (secondWorkObject != nullptr)
            GOB_RemoveObject(secondWorkObject);
        if (firstWorkObject != nullptr)
            GOB_RemoveObject(firstWorkObject);
    }
    if (gob->gob_f114 == -1) {
        gob->gob_f110 = 0;
    }
    gob->gob_f114 = -1;
}

// --- stretch_between_child_objects_draw_section ---
extern "C" {
void GOB_DisplayCelToQuad(GXObject *gob, int cel, int x0, int y0, int x1, int y1, int x2, int y2, int x3, int y3);
void stretch_between_child_objects_draw(GXObject *gob) {
    AngleEdges firstEdges;
    AngleEdges secondEdges;
    GXObject *objA;
    GXObject *objB;
    int dx;
    int dy;
    int firstY;
    int secondY;
    dx = gob->gob_xpos - gCameraXPosition - 0xa00000;
    dy = gob->gob_ypos - gCameraYPosition - 0x780000;
    objA = gob->work_ptr_slot<GXObject>(0);
    objB = gob->work_ptr_slot<GXObject>(1);
    if (objA)
        CLD_ComputeAngleEdges(objA, &firstEdges);
    else
        std::memset(&firstEdges, 0, sizeof firstEdges);
    if (objB)
        CLD_ComputeAngleEdges(objB, &secondEdges);
    else
        std::memset(&secondEdges, 0, sizeof secondEdges);
    if (dy > 0) {
        secondY = secondEdges.top - gCameraYPosition;
        firstY = firstEdges.top - gCameraYPosition;
    } else {
        secondY = secondEdges.bottom - gCameraYPosition;
        firstY = firstEdges.bottom - gCameraYPosition;
    }
    GOB_DisplayCelToQuad(gob, 0, firstEdges.left - gCameraXPosition, firstY, firstEdges.right - gCameraXPosition,
                         firstY, secondEdges.right - gCameraXPosition, secondY, secondEdges.left - gCameraXPosition,
                         secondY);
    if (dx > 0)
        GOB_DisplayCelToQuad(gob, 1, firstEdges.left - gCameraXPosition, firstEdges.top - gCameraYPosition,
                             secondEdges.left - gCameraXPosition, secondEdges.top - gCameraYPosition,
                             secondEdges.left - gCameraXPosition, secondEdges.bottom - gCameraYPosition,
                             firstEdges.left - gCameraXPosition, firstEdges.bottom - gCameraYPosition);
    else
        GOB_DisplayCelToQuad(gob, 1, firstEdges.right - gCameraXPosition, firstEdges.top - gCameraYPosition,
                             secondEdges.right - gCameraXPosition, secondEdges.top - gCameraYPosition,
                             secondEdges.right - gCameraXPosition, secondEdges.bottom - gCameraYPosition,
                             firstEdges.right - gCameraXPosition, firstEdges.bottom - gCameraYPosition);
}
}

// --- stretch_between_child_objects_init_section ---
extern "C" {

extern "C" void stretch_between_child_objects_init(GXObject *gob) {
    GXObject *childObject;

    childObject = GOB_AddObject(0, gob->gob_xpos, gob->gob_ypos, gob->load_data());
    if (childObject != nullptr) {
        gob->set_work_ptr_slot(0, childObject);
        childObject->gob_currentFrameIndex = 1;
        childObject->set_doit_fn(static_cast<GXDoItCallback>(nullptr));
        childObject->set_draw_fn(&GOB_DisplayObject);
        GOB_SetObjectDisplayPriority(reinterpret_cast<GXObject *>(childObject), 2);
    }
    childObject = GOB_AddObject(0, gob->gob_xpos, gob->gob_ypos, gob->load_data());
    if (childObject != nullptr) {
        gob->set_work_ptr_slot(1, childObject);
        childObject->gob_currentFrameIndex = 2;
        childObject->set_doit_fn(static_cast<GXDoItCallback>(nullptr));
        childObject->set_draw_fn(&GOB_DisplayObject);
        GOB_SetObjectDisplayPriority(reinterpret_cast<GXObject *>(childObject), 6);
    }
    GOB_SetObjectDisplayPriority(reinterpret_cast<GXObject *>(gob), 3);
    gob->gob_work7 = 0x10080;
}
}
