// Particles.cpp
//
// The particle manager: it keeps up to 1000 sprites, ages and moves them each tick and
// draws them as squares, the farthest first.
#include "TrackGameGlobal.h"
#include "TrackGame.h"
#include "ParticleManager.h"
#include "D3DConstants.h"
#include "Camera.h"
#include "PCRenderTarget.h"
#include "TextureMap.h"
#include "LightEmitter.h"   // LightManager
#include "FloatToIntFistp.h"

extern "C" void qsort(void* base, unsigned int num, unsigned int width,
                      int (*compare)(const void*, const void*));


extern "C" void* memset(void* dest, int c, unsigned int count);
#pragma intrinsic(memset)
// From FastMath.h.
float FastInvSqrt(float x);

static inline ParticleVec3 ParticleNormalize(const ParticleVec3& v)
{
    return v * FastInvSqrt(v.LengthSquared());
}

// Sprite-cell corner texture coordinates (61 cells; this file's .bss).
ParticleUVRect g_particleCellUVs[61];

ParticleManager::ParticleManager(int flags) : GameObject(flags)
{
    activeCount = 0;
    visibleCount = 0;
    gravity.x = 0.0f;
    gravity.y = -64.0f;
    gravity.z = 0.0f;
    texture = NULL;
    for (int i = 0; i < 1000; i++)
        particles[i] = NULL;
    vertexBuffer = NULL;
    indexBufferObject = NULL;
    indices = NULL;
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

ParticleManager* ParticleManager::Create(RenderTarget* parentArg, TextureMapManager* textures,
                                         const char* textureName, LightManager* lights)
{
    GameObject::SetRenderContext(parentArg);
    for (int i = 0; i < 1000; i++)
        particles[i] = new(__FILE__, 1162) Particle;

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
    quadVertexBuffer->Lock(DDLOCK_WAIT, &data, NULL);
    memset(data, 0, 4000 * 0x20);
    quadVertexBuffer->Unlock();

    indices = new(__FILE__, 1192) unsigned short[6000];
    if (!vertexBuffer || !indices || !indexBufferObject) {
        Release();
        return NULL;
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

    texture = reinterpret_cast<ParticleTexture*>(TerrainLoadTexture(textures, textureName, 0x115c, NULL, 0, 5, 6, NULL, 0x80,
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
    if (LpGame->paused)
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

// The normalize Render3D does twice: unit vectors are kept as they are.
//! codegen: written out, as Render3D expands it -> PARTICLES.md#particlemanagerrender3d
static inline Vector3 ParticleFrameNormalize(const Vector3& v)
{
    float lengthSquared = v.z * v.z + (v.x * v.x + v.y * v.y);
    if (lengthSquared == 1.0f)
        return v;
    float scale = FastInvSqrt(lengthSquared);
    return Vector3(scale * v.x, scale * v.y, scale * v.z);
}

static inline Vector3 operator-(const Vector3& v)
{
    return Vector3(-v.x, -v.y, -v.z);
}

static inline Vector3 ParticleFrameCross(const Vector3& a, const Vector3& b)
{
    return Vector3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
}

// Draws the visible particles as squares, back to front.
//! nonmatching -> PARTICLES.md#particlemanagerrender3d
int ParticleManager::Render3D()
{
    int i;
    if (activeCount <= 0 || LpGame->bladeRenderer)
        return 1;
    unsigned int color = 0;

    static Matrix4 s_particleWorld = IdentityMatrix();
    ((PCRenderTarget*)renderContext)->currentCamera->SetWorldMatrix(&s_particleWorld);

    // 3. Positions in, transformed vertices out.
    ParticleCornerVertex* data;
    indexBufferObject->Lock(1, (void**)&data, NULL);
    for (i = 0; i < activeCount; i++) {
        data[i].x = particles[i]->position.x;
        data[i].y = particles[i]->position.y + 0.5f;
        data[i].z = particles[i]->position.z;
    }
    indexBufferObject->Unlock();
    vertexBuffer->ProcessVertices(1, 0, activeCount, indexBufferObject, 0,
                                  ((PCRenderTarget*)renderContext)->device, 0);
    ParticleCornerVertex* screen;
    vertexBuffer->Lock(1, (void**)&screen, NULL);
    for (i = 0; i < activeCount; i++)
        particles[i]->vertex = (ParticleVertex*)&screen[i];

    // 4. Visible particles.
    visibleCount = 0;
    for (i = 0; i < activeCount; i++) {
        Particle* particle = particles[i];
        ParticleCornerVertex* vertex = (ParticleCornerVertex*)particle->vertex;
        if (vertex->z > 1.0f || vertex->z < 0.0f)
            continue;
        float half = ((PCRenderTarget*)renderContext)->currentCamera->focalLength * particle->size *
                     vertex->rhw;
        ParticleScreenRect* rect = &particle->screenRect;
        rect->left = vertex->x - half;
        if (rect->left > (float)((PCRenderTarget*)renderContext)->currentCamera->targetWidth)
            continue;
        rect->right = half + vertex->x;
        if (rect->right < 0.0f)
            continue;
        rect->top = vertex->y - half;
        if (rect->top > (float)((PCRenderTarget*)renderContext)->currentCamera->targetHeight)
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
    if ((((PCRenderTarget*)renderContext)->triRasterCaps & 0x100) &&
        !(((PCRenderTarget*)renderContext)->triRasterCaps & 0x80))
        vertexFog = 0;

    // 5. Light the corners in a frame 100 units in front of the scene camera.
    Camera* scene = LpGame->renderTarget->currentCamera;
    Vector3 scaled;
    scaled.x = scene->viewDirection.x * 100.0f;
    scaled.y = scene->viewDirection.y * 100.0f;
    scaled.z = scene->viewDirection.z * 100.0f;
    float lightX = scaled.x + scene->eyePosition.x;
    float lightY = scaled.y + scene->eyePosition.y;
    float lightZ = scaled.z + scene->eyePosition.z;
    Vector3 backward = -scene->viewDirection;
    Vector3 upward = scene->upDirection;
    // side = up x back; up' = back x side (up made perpendicular to the view).
    Vector3 side = ParticleFrameCross(upward, backward);
    Vector3 perp = ParticleFrameCross(backward, side);
    Vector3 up = ParticleFrameNormalize(perp);
    Vector3 back = ParticleFrameNormalize(backward);
    Matrix4 frame;
    Vector3 right = ParticleFrameCross(up, back);
    frame.m[0][0] = right.x;
    frame.m[0][1] = right.y;
    frame.m[0][2] = right.z;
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
    lightManager->LightVertices(&frame, 4, cornerNormals, corners, 0xc, NULL);
    corners[0].color &= 0xffffff;
    corners[1].color &= 0xffffff;
    corners[2].color &= 0xffffff;
    corners[3].color &= 0xffffff;

    // 6. Quads.
    float fogScale = 1.0f / (((PCRenderTarget*)renderContext)->currentCamera->farPlane -
                             ((PCRenderTarget*)renderContext)->currentCamera->nearPlane);
    unsigned int specular = 0;
    int alpha = 0;
    ParticleCornerVertex* quads;
    quadVertexBuffer->Lock(1, (void**)&quads, NULL);
    for (i = 0; i < visibleCount; i++) {
        Particle* particle = visible[i];
        ParticleCornerVertex* vertex = (ParticleCornerVertex*)particle->vertex;
        float z = vertex->z;
        float rhw = vertex->rhw;
        if (vertexFog) {
            Camera* camera = ((PCRenderTarget*)renderContext)->currentCamera;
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
                FloatToIntFistp((1.0f - particle->age / particle->lifetime) * 127.5f - 0.5f, &alpha);
                alpha <<= 24;
                color = particle->color | alpha;
            }
        } else if (!(flags & 1)) {
            alpha = 0xff000000;
            color = particle->color | 0xff000000;
        }

        int frame = particle->frame;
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
        ParticleScreenRect* rect = &particle->screenRect;
        float vTopLeft, vTopRight, vBottomRight, vBottomLeft;
        float uTopLeft, uTopRight, uBottomRight, uBottomLeft;
        if (rect->top < 0.0f) {
            float t = (0.0f - rect->top) / (rect->bottom - rect->top);
            vTopLeft = (g_particleCellUVs[frame].v3 - g_particleCellUVs[frame].v0) * t + g_particleCellUVs[frame].v0;
            rect->top = 0.0f;
            vTopRight = vTopLeft;
        } else {
            vTopLeft = g_particleCellUVs[frame].v0;
            vTopRight = g_particleCellUVs[frame].v1;
        }
        int height = ((PCRenderTarget*)renderContext)->currentCamera->targetHeight;
        if ((float)height < rect->bottom) {
            float t = ((float)height - rect->top) / (rect->bottom - rect->top);
            vBottomRight = (g_particleCellUVs[frame].v3 - vTopLeft) * t + vTopLeft;
            vBottomLeft = vBottomRight;
            rect->bottom = (float)(height - 1);
        } else {
            vBottomLeft = g_particleCellUVs[frame].v3;
            vBottomRight = g_particleCellUVs[frame].v2;
        }
        if (rect->left < 0.0f) {
            float t = (0.0f - rect->left) / (rect->right - rect->left);
            uBottomLeft = (g_particleCellUVs[frame].u1 - g_particleCellUVs[frame].u0) * t + g_particleCellUVs[frame].u0;
            rect->left = 0.0f;
            uTopLeft = uBottomLeft;
        } else {
            uBottomLeft = g_particleCellUVs[frame].u3;
            uTopLeft = g_particleCellUVs[frame].u0;
        }
        int width = ((PCRenderTarget*)renderContext)->currentCamera->targetWidth;
        if ((float)width <= rect->right) {
            float t = ((float)width - rect->left) / (rect->right - rect->left);
            uTopRight = (g_particleCellUVs[frame].u1 - uTopLeft) * t + uTopLeft;
            uBottomRight = uTopRight;
            rect->right = (float)(width - 1);
        } else {
            uBottomRight = g_particleCellUVs[frame].u2;
            uTopRight = g_particleCellUVs[frame].u1;
        }

        out->specular = specular;
        out->tu = uTopLeft;
        out->tv = vTopLeft;
        out->x = rect->left;
        out->y = rect->top;
        out->z = z;
        out->rhw = rhw;
        out++;
        out->tu = uTopRight;
        out->tv = vTopRight;
        out->specular = specular;
        out->x = rect->right;
        out->y = rect->top;
        out->z = z;
        out->rhw = rhw;
        out++;
        out->tv = vBottomRight;
        out->tu = uBottomRight;
        out->specular = specular;
        out->x = rect->right;
        out->y = rect->bottom;
        out->z = z;
        out->rhw = rhw;
        out++;
        out->tu = uBottomLeft;
        out->tv = vBottomLeft;
        out->specular = specular;
        out->x = rect->left;
        out->y = rect->bottom;
        out->z = z;
        out->rhw = rhw;
    }
    vertexBuffer->Unlock();
    quadVertexBuffer->Unlock();

    // 7. Draw.
    ((TextureMap*)texture)->Bind();
    ((PCRenderTarget*)renderContext)->SetRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, 1, 0);
    if (((TextureMap*)texture)->mapFormat != 0x115c)
        ((PCRenderTarget*)renderContext)->SetRenderState(D3DRENDERSTATE_STIPPLEDALPHA, 1, 0);
    ((PCRenderTarget*)renderContext)->SetTextureBlend(4, 0);
    ((PCRenderTarget*)renderContext)->DrawIndexedPrimitiveVB(4, (int)quadVertexBuffer, 0,
                                                             visibleCount * 4, (int)indices,
                                                             visibleCount * 6, 0);
    if (((TextureMap*)texture)->mapFormat != 0x115c)
        ((PCRenderTarget*)renderContext)->SetRenderState(D3DRENDERSTATE_STIPPLEDALPHA, 0, 0);
    ((PCRenderTarget*)renderContext)->SetRenderState(D3DRENDERSTATE_ALPHABLENDENABLE, 0, 0);
    ((PCRenderTarget*)renderContext)->SetTextureBlend(2, 0);
    return 1;
}
