// GameUiHelpers.cpp
//
// The gate crossing test, the line intersection and the profile helpers.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "GameUiHelpers.h"

#include "BikeRace.h"

int CrossesGate(Vector3* from, Vector3* to, RaceGate* gate, int direction)
{
    float u;
    float t;
    float dy;
    float p0x, p0y, d0x, d0y, p1x, p1y, d1x, d1y;

    if (!from || !to || !gate) {
        return 0;
    }
    if (to->x == 0.0f && to->y == 0.0f && to->z == 0.0f) {
        return 0;
    }
    p0x = to->x;
    p0y = to->z;
    d0x = from->x - to->x;
    d0y = from->z - to->z;
    p1x = gate->center.x - gate->halfExtents.x;
    p1y = gate->center.z - gate->halfExtents.z;
    d1x = gate->halfExtents.x * 2.0f;
    d1y = gate->halfExtents.z * 2.0f;
    if (!IntersectLines(p0x, p0y, d0x, d0y, p1x, p1y, d1x, d1y, &t, &u)) {
        return 0;
    }
    if (t < 0.0f || t > 1.0f) {
        return 0;
    }
    if (u < 0.0f || u > 1.0f) {
        return 0;
    }
    dy = from->y - to->y;
    if (dy * t + to->y - gate->center.y > gate->height) {
        return 0;
    }
    if (direction) {
        if ((from->z - to->z) * gate->direction.z + (from->x - to->x) * gate->direction.x +
                dy * gate->direction.y < 0.0f) {
            return 0;
        }
    }
    return 1;
}

int IntersectLines(float p0x, float p0y, float d0x, float d0y,
                          float p1x, float p1y, float d1x, float d1y,
                          float* t, float* u)
{
    if (!t || !u) {
        return 0;
    }
    *t = d0y * d1x - d0x * d1y;
    if (*t == 0.0f) {
        return 0;
    }
    *t = ((p1y - p0y) * d1x + (p0x - p1x) * d1y) / *t;
    if (d1x != 0.0f) {
        *u = (*t * d0x + p0x - p1x) / d1x;
    } else {
        *u = (*t * d0y + p0y - p1y) / d1y;
    }
    return 1;
}

float ReadIniFloat(const char* section, const char* key, double defaultValue,
                            const char* path)
{
    char text[0x100];

    GetPrivateProfileStringA(section, key, "NONE", text, sizeof(text), path);
    if (strcmp(text, "NONE") == 0) {
        return defaultValue;
    }
    return atof(text);
}

void ReadIniString(const char* section, const char* key, const char* defaultValue,
                           char* buffer, int size, const char* file)
{
    char directory[200];
    char path[260];

    if (!strstr(file, "\\")) {
        GetCurrentDirectoryA(MAX_PATH, directory);
        sprintf(path, "%s\\%s", directory, file);
    } else {
        strcpy(path, file);
    }
    GetPrivateProfileStringA(section, key, defaultValue, buffer, size, path);
}

int ReadIniInt(const char* section, const char* key, int defaultValue,
                          const char* file)
{
    char directory[200];
    char path[260];

    if (!strstr(file, "\\")) {
        GetCurrentDirectoryA(MAX_PATH, directory);
        sprintf(path, "%s\\%s", directory, file);
    } else {
        strcpy(path, file);
    }
    return GetPrivateProfileIntA(section, key, defaultValue, path);
}

void WriteIniString(const char* section, const char* key, const char* value,
                           const char* file)
{
    char directory[200];
    char path[260];

    if (!strstr(file, "\\")) {
        GetCurrentDirectoryA(MAX_PATH, directory);
        sprintf(path, "%s\\%s", directory, file);
    } else {
        strcpy(path, file);
    }
    WritePrivateProfileStringA(section, key, value, path);
}
