// The COMDAT order probe of docs/compiler/COMDAT_ORDER.md.
// tests/test_vc6_comdat_order.py compiles it with VC6 SP3, reads the front
// end's class keys under a debugger and checks the object's order. The test
// respells `slot` and permutes MakeShape's cases in scratch copies.

int early;  // an identifier that exists before Shape's members

struct Shape {
    virtual ~Shape();
    virtual int Area();
    int slot;
};

struct Circle : Shape { int Area(); };
struct Square : Shape { int Area(); };
struct Triangle : Shape { int Area(); };
struct Hexagon : Shape { int Area(); };
struct Octagon : Shape { int Area(); };
struct Ellipse : Shape { int Area(); };

// One function needs all six vtables, so their RTTI records follow it as one
// group, in descending key order.
Shape* MakeShape(int kind)
{
    switch (kind) {
    case 0: return new Circle;
    case 1: return new Square;
    case 2: return new Triangle;
    case 3: return new Hexagon;
    case 4: return new Octagon;
    case 5: return new Ellipse;
    }
    return 0;
}

// A virtual base with constructors gives vtordisp thunks, which keep the
// front end's (ascending key) order.
struct Joint {
    virtual ~Joint();
    virtual int Bend();
};

struct Elbow : virtual Joint { Elbow(); int Bend(); };
struct Knee : virtual Joint { Knee(); int Bend(); };
struct Wrist : virtual Joint { Wrist(); int Bend(); };

Elbow::Elbow() {}
Knee::Knee() {}
Wrist::Wrist() {}
int Elbow::Bend() { return 1; }
int Knee::Bend() { return 2; }
int Wrist::Bend() { return 3; }
