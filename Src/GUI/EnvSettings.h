#ifndef ENV_H
#define ENV_H

#pragma once

struct EnvSettings {
    // Top gradient color (RGB)
    float background[3] = { 0.0f, 0.1f, 0.21f };
    // Bottom gradient color (RGB)
    float backgroundBottom[3] = { 0.0f, 0.0f, 0.0f };
    float rotation[3]   = { 0.0f, 0.0f, 0.0f };
    float objectSize = 5.0f;
    float bebotSize  = 10.0f;
    bool  spawnRequested = false;
};
struct ProgressBar{
    float progress = 0.0;
    bool startdrawing = false;
};

#endif //ENV_H
