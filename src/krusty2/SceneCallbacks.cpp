// SceneCallbacks.cpp
//
// The scene reader's logging calls. The shipped game logs nothing: each
// returns at once.
#include "SceneManager.h"

void Scene::LogParameter(const char*, const char*, const char*) {}
void Scene::LogParameter(const char*, const char*, float) {}
void Scene::LogParameter(const char*, const char*, int) {}
void Scene::LogParameter(const char*, const char*, const Vector3*) {}
//! codegen: its own function, so its calls stay apart from LogParameter's -> SCENE_CALLBACKS.md#logdefaultparameter
void Scene::LogDefaultParameter(const char*, const char*, const char*) {}

void Scene::LogMessage(const char*) {}
