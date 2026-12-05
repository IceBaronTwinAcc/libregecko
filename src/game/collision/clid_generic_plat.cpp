#include "gex/game/object.h"
#include "gex/game/collision.h"
extern "C" {

void collision_event_handler(GXObject *gob, CollisionEvent *event);
void CLID_GenericPlat(GXObject *gob, CollisionEvent *event) {
    GXObject *parent;
    int x;
    int y;
    int xold;
    int yold;
    int dx;
    int dy;
    int dxold;
    int dyold;
    parent = gob->parent();
    x = gob->gob_xpos;
    y = gob->gob_ypos;
    xold = gob->gob_xold;
    yold = gob->gob_yold;
    dx = 0;
    if (parent) {
        dy = 0;
        dxold = 0;
        dyold = 0;
        while (parent->parent()) {
            dx += parent->gob_xpos;
            dy += parent->gob_ypos;
            dxold += parent->gob_xold;
            dyold += parent->gob_yold;
            parent = parent->parent();
        }
        gob->gob_xpos = parent->gob_xpos + dx + x;
        gob->gob_ypos = parent->gob_ypos + dy + y;
        gob->gob_xold = parent->gob_xold + dxold + xold;
        gob->gob_yold = parent->gob_yold + dyold + yold;
    }
    collision_event_handler(gob, event);
    if (gob->parent()) {
        gob->gob_xpos = x;
        gob->gob_ypos = y;
        gob->gob_xold = xold;
        gob->gob_yold = yold;
    }
}
}
