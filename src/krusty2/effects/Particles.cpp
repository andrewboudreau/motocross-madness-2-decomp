// Particles.cpp -- reconstruction of D:\aardvark\VC\krusty2\Particles.cpp (0x0056fa00).
//
// Ownership: the file's own __FILE__ references (0x004ba4f1, 0x004ba5c8) are the two debug
// `new`s in ParticleManager's slot 27; the other ParticleManager methods are contiguous with it.
#include "../../reconstructed/TrackGameGlobal.h"
#include "../../reconstructed/TrackGame.h"
#include "effects/ParticleManager.h"
#include "../../reconstructed/D3DConstants.h"
#include "../../reconstructed/Camera.h"
#include "../../reconstructed/PCRenderTarget.h"
#include "../../reconstructed/TextureMap.h"
#include "../../reconstructed/LightEmitter.h"   // LightManager
#include "math/FloatToIntFistp.h"

extern "C" void qsort(void* base, unsigned int num, unsigned int width,
                      int (*compare)(const void*, const void*));   // 0x00534426


extern "C" void* memset(void* dest, int c, unsigned int count);
#pragma intrinsic(memset)
// 0x00460c00 (math/FastMath.h).
float FastInvSqrt(float x);

static inline ParticleVec3 ParticleNormalize(const ParticleVec3& v)
{
    return v * FastInvSqrt(v.LengthSquared());
}

// 0x00689158: sprite-cell corner texture coordinates (61 cells; this file's .bss).
ParticleUVRect g_particleCellUVs[61];

ParticleManager::ParticleManager(int flags) : GameObject(flags)
{
    activeCount = 0;
    visibleCount = 0;
    gravity.x = 0.0f;
    gravity.y = -64.0f;
    gravity.z = 0.0f;
    texture = 0;
    for (int i = 0; i < 1000; i++)
        particles[i] = 0;
    vertexBuffer = 0;
    indexBufferObject = 0;
    indices = 0;
    field_0x1f90 = 1;
}

ParticleManager::~ParticleManager()
{
    if (texture)
        texture->Release();
    for (int i = 0; i < 1000; i++) {
        if (particles[i])
            delete particles[i];
    }
    if (indices)
        delete indices;
    if (vertexBuffer)
        vertexBuffer->Release();
    if (indexBufferObject)
        indexBufferObject->Release();
}

ParticleManager* ParticleManager::Create(int parentArg, TextureMapManager* textures,
                                         const char* textureName, LightManager* lights)
{
    GameObject::SetRenderContext((void*)parentArg);
    for (int i = 0; i < 1000; i++)
        particles[i] = new(__FILE__, 0x48a) Particle;

    ParticleVertexBufferDesc desc;
    desc.size = sizeof(desc);
    desc.caps = D3DVBCAPS_SYSTEMMEMORY;
    desc.fvf = D3DFVF_TLVERTEX;
    desc.vertexCount = 1500;
    ((ParticleRenderContext*)renderContext)->device->direct3D->CreateVertexBuffer(&desc, &vertexBuffer, 0);
    desc.fvf = D3DFVF_LVERTEX;
    ((ParticleRenderContext*)renderContext)->device->direct3D->CreateVertexBuffer(&desc, &indexBufferObject, 0);
    desc.fvf = D3DFVF_TLVERTEX;
    desc.vertexCount = 4000;
    ((ParticleRenderContext*)renderContext)->device->direct3D->CreateVertexBuffer(&desc, &quadVertexBuffer, 0);

    void* data;
    quadVertexBuffer->Lock(DDLOCK_WAIT, &data, 0);
    memset(data, 0, 4000 * 0x20);
    quadVertexBuffer->Unlock();

    indices = new(__FILE__, 0x4a8) unsigned short[6000];
    if (!vertexBuffer || !indices || !indexBufferObject) {
        Release();
        return 0;
    }
    for (i = 0; i < 1000; i++) {
        indices[i * 6] = i * 4;
        indices[i * 6 + 1] = i * 4 + 1;
        indices[i * 6 + 2] = i * 4 + 2;
        indices[i * 6 + 3] = i * 4;
        indices[i * 6 + 4] = i * 4 + 2;
        indices[i * 6 + 5] = i * 4 + 3;
    }
    field_0x1f90 = 1;

    for (i = 0; i < 14; i++) {
        int row = i / 4;
        int col = i - row * 4;
        float v = row * 0.25f;
        float u = col * 0.25f;
        g_particleCellUVs[i].u0 = u;
        g_particleCellUVs[i].v0 = v;
        g_particleCellUVs[i].u1 = u + 0.25f;
        g_particleCellUVs[i].v1 = v;
        g_particleCellUVs[i].u2 = u + 0.25f;
        v += 0.25f;
        g_particleCellUVs[i].v2 = v;
        g_particleCellUVs[i].u3 = u;
        g_particleCellUVs[i].v3 = v;
    }
    for (i = 14; i < 18; i++) {
        int row = (i - 14) / 2;
        int col = i - (row * 2 + 14);
        float v = row * 0.125f + 0.75f;
        float u = col * 0.125f + 0.25f;
        g_particleCellUVs[i].u0 = u;
        g_particleCellUVs[i].v0 = v;
        g_particleCellUVs[i].u1 = u + 0.125f;
        g_particleCellUVs[i].v1 = v;
        g_particleCellUVs[i].u2 = u + 0.125f;
        v += 0.125f;
        g_particleCellUVs[i].v2 = v;
        g_particleCellUVs[i].u3 = u;
        g_particleCellUVs[i].v3 = v;
    }
    for (i = 29; i < 45; i++) {
        int row = (i - 29) / 4;
        int col = i - row * 4 - 29;
        float v = row * 0.0625f + 0.75f;
        float u = col * 0.0625f + 0.5f;
        g_particleCellUVs[i].u0 = u;
        g_particleCellUVs[i].v0 = v;
        g_particleCellUVs[i].u1 = u + 0.0625f;
        g_particleCellUVs[i].v1 = v;
        g_particleCellUVs[i].u2 = u + 0.0625f;
        v += 0.0625f;
        g_particleCellUVs[i].v2 = v;
        g_particleCellUVs[i].u3 = u;
        g_particleCellUVs[i].v3 = v;
    }
    for (i = 45; i < 61; i++) {
        int row = (i - 45) / 4;
        int col = i - row * 4 - 45;
        float v = row * 0.0625f + 0.75f;
        float u = col * 0.0625f + 0.75f;
        g_particleCellUVs[i].u0 = u;
        g_particleCellUVs[i].v0 = v;
        g_particleCellUVs[i].u1 = u + 0.0625f;
        g_particleCellUVs[i].v1 = v;
        g_particleCellUVs[i].u2 = u + 0.0625f;
        v += 0.0625f;
        g_particleCellUVs[i].v2 = v;
        g_particleCellUVs[i].u3 = u;
        g_particleCellUVs[i].v3 = v;
    }

    texture = reinterpret_cast<ParticleTexture*>(TerrainLoadTexture(textures, textureName, 0x115c, 0, 0, 5, 6, 0, 0x80,
                                    0xff00ff, 1, 1));
    texture->CreateTextureSurface(1, 0, 0);

    corners[0].x = 1.0f;
    corners[0].y = 1.0f;
    corners[0].z = 0.0f;
    corners[1].x = -1.0f;
    corners[1].y = 1.0f;
    corners[1].z = 0.0f;
    corners[2].x = 1.0f;
    corners[2].y = -1.0f;
    corners[2].z = 0.0f;
    corners[3].x = -1.0f;
    corners[3].y = -1.0f;
    corners[3].z = 0.0f;
    cornerNormals[0] = ParticleNormalize(ParticleVec3(1.0f, 1.0f, 0.25f));
    cornerNormals[1] = ParticleNormalize(ParticleVec3(-1.0f, 1.0f, 0.25f));
    cornerNormals[2] = ParticleNormalize(ParticleVec3(1.0f, -1.0f, 0.25f));
    cornerNormals[3] = ParticleNormalize(ParticleVec3(-1.0f, -1.0f, 0.25f));
    lightManager = lights;
    return this;
}

int ParticleManager::AddParticle(float age, const ParticleVec3* position, int frame, float size,
                                 float lifetime, float growth, unsigned int flags, int color)
{
    if (activeCount != 1000) {
        particles[activeCount]->age = age;
        particles[activeCount]->position = *position;
        particles[activeCount]->frame = frame;
        particles[activeCount]->size = size;
        particles[activeCount]->lifetime = lifetime;
        particles[activeCount]->growth = growth;
        particles[activeCount]->flags = flags;
        particles[activeCount]->color = color;
        activeCount++;
        return 1;
    }
    return 0;
}

int ParticleManager::Tick(float dt)
{
    if (g_TrackGame->paused)
        return 1;
    float ms = dt * 1000.0f;
    for (int i = 0; i < activeCount; i++) {
        Particle** slot = &particles[i];
        (*slot)->age += ms;
        Particle* particle = *slot;
        if (particle->age > particle->lifetime) {
            *slot = particles[activeCount - 1];
            particles[activeCount - 1] = particle;
            activeCount--;
        } else {
            if (particle->flags & Particle::Grow)
                particle->size += dt * particle->growth;
            particle = *slot;
            if (particle->flags & Particle::IntegratePosition) {
                particle->position += particle->velocity * dt;
            }
            particle = *slot;
            if (particle->flags & Particle::ApplyGravity) {
                particle->velocity += gravity * dt;
            }
        }
    }
    return 1;
}

int CompareParticleDepth(const void* a, const void* b)
{
    ParticleVertex* va = (*(Particle**)a)->vertex;
    ParticleVertex* vb = (*(Particle**)b)->vertex;
    if (va->z > vb->z)
        return -1;
    if (va->z < vb->z)
        return 1;
    return 0;
}

// The normalize retail inlines twice: unit vectors are kept as they are.
static inline Vector3 ParticleFrameNormalize(float x, float y, float z)
{
    float lengthSquared = z * z + (x * x + y * y);
    if (lengthSquared == 1.0f)
        return Vector3(x, y, z);
    float scale = FastInvSqrt(lengthSquared);
    return Vector3(scale * x, scale * y, scale * z);
}

static inline Vector3 ParticleFrameCross(const Vector3& a, const Vector3& b)
{
    return Vector3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
}

// 0x004bac60
int ParticleManager::Render3D()
{
    int i;
    unsigned int color = 0;
    if (activeCount <= 0 || g_TrackGame->bladeRenderer)
        return 1;

    static Matrix4 s_particleWorld = IdentityMatrix();
    PCRenderTarget* target = (PCRenderTarget*)renderContext;
    target->currentCamera->SetWorldMatrix(&s_particleWorld);

    // 3. Positions in, transformed vertices out.
    ParticleVertexBuffer* source = indexBufferObject;
    ParticleVertexBuffer* transformed = vertexBuffer;
    char* data;
    source->Lock(1, (void**)&data, 0);
    for (i = 0; i < activeCount; i++) {
        float* out = (float*)(data + i * 0x20);
        out[0] = particles[i]->position.x;
        out[1] = particles[i]->position.y + 0.5f;
        out[2] = particles[i]->position.z;
    }
    source->Unlock();
    transformed->ProcessVertices(1, 0, activeCount, source, 0, target->device, 0);
    char* screen;
    transformed->Lock(1, (void**)&screen, 0);
    for (i = 0; i < activeCount; i++)
        particles[i]->vertex = (ParticleVertex*)(screen + i * 0x20);

    // 4. Visible particles.
    visibleCount = 0;
    for (i = 0; i < activeCount; i++) {
        Particle* particle = particles[i];
        ParticleCornerVertex* vertex = (ParticleCornerVertex*)particle->vertex;
        if (vertex->z > 1.0f || vertex->z < 0.0f)
            continue;
        Camera* camera = target->currentCamera;
        float half = camera->focalLength * particle->size * vertex->rhw;
        ParticleScreenRect* rect = &particle->screenRect;
        rect->left = vertex->x - half;
        if (rect->left > (float)target->currentCamera->targetWidth)
            continue;
        rect->right = half + vertex->x;
        if (rect->right < 0.0f)
            continue;
        rect->top = vertex->y - half;
        if (rect->top > (float)target->currentCamera->targetHeight)
            continue;
        rect->bottom = half + vertex->y;
        if (rect->bottom < 0.0f)
            continue;
        visible[visibleCount] = particle;
        visibleCount++;
    }
    if (visibleCount == 0)
        return 1;
    qsort(visible, visibleCount, 4, CompareParticleDepth);

    // Per-vertex fog unless the device fogs by table without vertex fog.
    int vertexFog = 1;
    if ((target->triRasterCaps & 0x100) && !(target->triRasterCaps & 0x80))
        vertexFog = 0;

    // 5. Light the corners in a frame 100 units in front of the scene camera.
    Camera* scene = g_TrackGame->renderTarget->currentCamera;
    Vector3 scaled;
    scaled.x = scene->viewDirection.x * 100.0f;
    scaled.y = scene->viewDirection.y * 100.0f;
    scaled.z = scene->viewDirection.z * 100.0f;
    float lightX = scaled.x + scene->eyePosition.x;
    float lightY = scaled.y + scene->eyePosition.y;
    float lightZ = scaled.z + scene->eyePosition.z;
    Vector3 backward(-scene->viewDirection.x, -scene->viewDirection.y, -scene->viewDirection.z);
    Vector3 upward = scene->upDirection;
    // side = up x back; up' = back x side (up made perpendicular to the view).
    Vector3 side = ParticleFrameCross(upward, backward);
    Vector3 perp = ParticleFrameCross(backward, side);
    Vector3 up = ParticleFrameNormalize(perp.x, perp.y, perp.z);
    Vector3 back = ParticleFrameNormalize(backward.x, backward.y, backward.z);
    Matrix4 frame;
    frame.m[0][0] = up[1] * back[2] - up[2] * back[1];
    frame.m[0][1] = back[0] * up[2] - up[0] * back[2];
    frame.m[0][2] = up[0] * back[1] - back[0] * up[1];
    frame.m[0][3] = 0.0f;
    frame.m[1][0] = up[0];
    frame.m[1][1] = up[1];
    frame.m[1][2] = up[2];
    frame.m[1][3] = 0.0f;
    frame.m[2][0] = back[0];
    frame.m[2][1] = back[1];
    frame.m[2][2] = back[2];
    frame.m[2][3] = 0.0f;
    frame.m[3][0] = lightX;
    frame.m[3][1] = lightY;
    frame.m[3][2] = lightZ;
    frame.m[3][3] = 1.0f;
    lightManager->LightVertices(&frame, 4, cornerNormals, corners, 0xc, 0);
    for (i = 0; i < 4; i++)
        corners[i].color &= 0xffffff;

    // 6. Quads.
    Camera* camera = target->currentCamera;
    float fogScale = 1.0f / (camera->farPlane - camera->nearPlane);
    unsigned int alpha = 0;
    unsigned int specular = 0;
    ParticleCornerVertex* quads;
    quadVertexBuffer->Lock(1, (void**)&quads, 0);
    for (i = 0; i < visibleCount; i++) {
        Particle* particle = visible[i];
        ParticleCornerVertex* vertex = (ParticleCornerVertex*)particle->vertex;
        float z = vertex->z;
        float rhw = vertex->rhw;
        if (vertexFog) {
            const float* m = camera->screenMatrix[0].m[0];
            float viewZ = m[10] * particle->position.z + m[6] * particle->position.y +
                          m[2] * particle->position.x + m[14];
            float fog = 1.0f - (viewZ - camera->nearPlane) * fogScale;
            if (fog < 0.0f)
                fog = 0.0f;
            else if (fog > 1.0f)
                fog = 1.0f;
            int fogLevel;
            FloatToIntFistp(fog * 255.0f, &fogLevel);
            specular = (unsigned int)fogLevel << 24;
        }
        unsigned int flags = particle->flags;
        if (flags & 2) {
            if (!(flags & 1)) {
                int fade;
                FloatToIntFistp((1.0f - particle->age / particle->lifetime) * 127.5f - 0.5f, &fade);
                alpha = (unsigned int)fade << 24;
                color = particle->color | alpha;
            }
        } else if (!(flags & 1)) {
            alpha = 0xff000000;
            color = particle->color | 0xff000000;
        }

        ParticleCornerVertex* out = quads + i * 4;
        if (particle->flags & 0x800) {
            out[0].color = color;
            out[1].color = color;
            out[2].color = color;
            out[3].color = color;
        } else {
            out[0].color = corners[0].color | alpha;
            out[1].color = corners[1].color | alpha;
            out[2].color = corners[2].color | alpha;
            out[3].color = corners[3].color | alpha;
        }

        // Clip the square to the target and the cell's texture coordinates with it.
        const ParticleUVRect& cell = g_particleCellUVs[particle->frame];
        ParticleScreenRect* rect = &particle->screenRect;
        float vTopLeft, vTopRight, vBottomRight, vBottomLeft;
        float uTopLeft, uTopRight, uBottomRight, uBottomLeft;
        if (rect->top < 0.0f) {
            float t = -rect->top / (rect->bottom - rect->top);
            vTopLeft = (cell.v3 - cell.v0) * t + cell.v0;
            rect->top = 0.0f;
            vTopRight = vTopLeft;
        } else {
            vTopLeft = cell.v0;
            vTopRight = cell.v1;
        }
        int height = camera->targetHeight;
        if ((float)height < rect->bottom) {
            float t = ((float)height - rect->top) / (rect->bottom - rect->top);
            vBottomRight = (cell.v3 - vTopLeft) * t + vTopLeft;
            vBottomLeft = vBottomRight;
            rect->bottom = (float)(height - 1);
        } else {
            vBottomLeft = cell.v3;
            vBottomRight = cell.v2;
        }
        if (rect->left < 0.0f) {
            float t = -rect->left / (rect->right - rect->left);
            uBottomLeft = (cell.u1 - cell.u0) * t + cell.u0;
            rect->left = 0.0f;
            uTopLeft = uBottomLeft;
        } else {
            uBottomLeft = cell.u3;
            uTopLeft = cell.u0;
        }
        int width = camera->targetWidth;
        if ((float)width <= rect->right) {
            float t = ((float)width - rect->left) / (rect->right - rect->left);
            uTopRight = (cell.u1 - uTopLeft) * t + uTopLeft;
            uBottomRight = uTopRight;
            rect->right = (float)(width - 1);
        } else {
            uBottomRight = cell.u2;
            uTopRight = cell.u1;
        }

        out[0].specular = specular;
        out[0].tu = uTopLeft;
        out[0].tv = vTopLeft;
        out[0].x = rect->left;
        out[0].y = rect->top;
        out[0].z = z;
        out[0].rhw = rhw;
        out[1].tu = uTopRight;
        out[1].tv = vTopRight;
        out[1].specular = specular;
        out[1].x = rect->right;
        out[1].y = rect->top;
        out[1].z = z;
        out[1].rhw = rhw;
        out[2].tv = vBottomRight;
        out[2].tu = uBottomRight;
        out[2].specular = specular;
        out[2].x = rect->right;
        out[2].y = rect->bottom;
        out[2].z = z;
        out[2].rhw = rhw;
        out[3].tu = uBottomLeft;
        out[3].tv = vBottomLeft;
        out[3].specular = specular;
        out[3].x = rect->left;
        out[3].y = rect->bottom;
        out[3].z = z;
        out[3].rhw = rhw;
    }
    transformed->Unlock();
    quadVertexBuffer->Unlock();

    // 7. Draw.
    ((TextureMap*)texture)->Bind();
    target->SetRenderState(0x1b, 1, 0);
    if (((TextureMap*)texture)->mapFormat != 0x115c)
        target->SetRenderState(0x21, 1, 0);
    target->SetTextureBlend(4, 0);
    target->DrawIndexedPrimitiveVB(4, (int)quadVertexBuffer, 0, visibleCount * 4, (int)indices,
                                   visibleCount * 6, 0);
    if (((TextureMap*)texture)->mapFormat != 0x115c)
        target->SetRenderState(0x21, 0, 0);
    target->SetRenderState(0x1b, 0, 0);
    target->SetTextureBlend(2, 0);
    return 1;
}
