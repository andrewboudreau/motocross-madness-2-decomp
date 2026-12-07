// TransparencyMod.h
//
// The transparency modifier of TransparencyMod.cpp.
#ifndef TRANSPARENCY_MOD_H
#define TRANSPARENCY_MOD_H

#include "D3DIMSoultreeModifier.h"

// A modifier that makes a model transparent or opaque. While isTransparent
// differs from appliedState, ModifyMesh counts the surfaces drawn; after a
// whole level of detail it latches isTransparent into appliedState. Each
// surface gets the alpha byte in its vertex colours when isTransparent is
// set, opaque colours otherwise, and the object's materials get the
// matching alpha flag.
class TransparencyMod : public D3DIMSoultreeModifier {
public:
    explicit TransparencyMod(int flags);
    virtual ~TransparencyMod();
    virtual void ModifyMesh(D3DIMSoultreeObject* object, SoultreeSurface* mesh,
                            SoultreeSurface** out);

    int appliedState;                          // state last applied to a whole level of detail
    int isTransparent;                         // 1: transparent
    unsigned char alpha;                       // 0x80 by default; ArcadeObject's loader stores its `alpha`
    unsigned char surfacesDrawn;               // surfaces drawn since isTransparent changed
};

#endif
