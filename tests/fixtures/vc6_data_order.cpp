// VC6 SP3 /O2 data placement probes (docs/compiler/DATA_ORDER.md).
// tests/test_vc6_data_order.py compiles this file and checks the .bss and
// .data order of its symbols against tools/data_order.py. The comments give
// each identifier's walk bucket.

struct Vector3
{
    float x, y, z;
    Vector3(float a, float b, float c) : x(a), y(b), z(c) {}
};

// A constructor call is a dynamic initialiser: .bss, in walk order.
static const Vector3 kVec3Zero(0.0f, 0.0f, 0.0f);   // 40
static const Vector3 kVec3XAxis(1.0f, 0.0f, 0.0f);  // 689
static const Vector3 kVec3YAxis(0.0f, 1.0f, 0.0f);  // 953
static const Vector3 kVec3ZAxis(0.0f, 0.0f, 1.0f);  // 146

// File statics and globals share the walk; the identifier is hashed.
static int s_lastTime;     // 518
int g_score;               // 733
static int s_frameCount;   // 232
int g_lives;               // 364

// The same bucket (495): the later declaration comes first.
static int ae;
static int ba;

// All-zero constants follow the walk in definition order.
static int s_zeroB = 0;    // 641
static int s_zeroA = 0;    // 640

// Other constants go to .data in definition order.
static int s_dataEarly = 1;  // 350
static int s_dataLate = 2;   // 233

// A class's static member is hashed by its decorated name.
struct Registry
{
    static int s_count;    // ?s_count@Registry@@2HA: 675
    static int s_shared;   // ?s_shared@Registry@@2HA: 957
};
int Registry::s_shared;
int Registry::s_count;

// A namespace's variables come out together, where "Config" (181) falls,
// in the namespace's own 256-bucket order.
namespace Config
{
    int s_level;           // 225 of 256
    int s_volume;          // 199 of 256
}

// A local static is hashed by its decorated name, ?s_calls@?1??CountCall@@YAHXZ@4HA: 390.
int CountCall()
{
    static int s_calls;
    return ++s_calls;
}

float UseAll()
{
    return kVec3Zero.x + kVec3XAxis.x + kVec3YAxis.y + kVec3ZAxis.z
        + s_lastTime + g_score + s_frameCount + g_lives + ae + ba + s_zeroA + s_zeroB
        + s_dataEarly + s_dataLate + Registry::s_count + Registry::s_shared
        + Config::s_level + Config::s_volume + CountCall();
}
