/**
 * \file plugin/glbsketch_plugin.h
 * \brief What a plug-in with one version of glbsketch gives to the window: plain C, so that it may be made by any compiler.
 *
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * \author ShadobaDev <shadobadev@gmail.com>
 * \date 2027-01-01
 *
 * \copyright Copyright (c) 2027 Bartlomiej Mucha <shadobadev@gmail.com>
 */

#ifndef GLBSKETCH_PLUGIN_H
#define GLBSKETCH_PLUGIN_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Once this is released, another number whenever anything below changes: a plug-in with another one is refused. */
#define GLBSKETCH_PLUGIN_EDGE 1

/* The one name a plug-in has: a GlbsketchPluginEntry. */
#define GLBSKETCH_PLUGIN_ENTRY "glbsketch_plugin"

typedef struct GlbsketchPluginNames {
    const char* const* names; /* UTF-8 */
    size_t             count;
} GlbsketchPluginNames;

/* glbsketch::Shot and glbsketch::DrawOptions, each field by its name there. */
typedef struct GlbsketchPluginJob {
    float   at[3], yaw, pitch, roll, width;
    int32_t lens, keepVerticals;

    int32_t              sun;
    float                sunYaw, sunHeight;
    GlbsketchPluginNames sources;

    GlbsketchPluginNames versionsOf, versions; /* As many of each: a thing, and which version of it is shown. */
    GlbsketchPluginNames hidden;

    int32_t              pictureWidth, pictureHeight, fineness, shade, grid, occlusion;
    uint32_t             threads;
    float                line, gridEvery;
    GlbsketchPluginNames subjects;

    int32_t insidePictures; /* The parts that tell of the inside are wanted too. */
} GlbsketchPluginJob;

/* How near a pixel is to having a line: degrees and metres, each with the limit. */
typedef struct GlbsketchPluginGap {
    float turn, turnOfLine, step, stepOfLine;
} GlbsketchPluginGap;

/*
 * What goes wrong is written into `problem`, `room` bytes with the closing zero, and null is given back. What is given by make, read and
 * draw is given back to drop, dropScene and dropDrawing of the same plug-in.
 */
typedef struct GlbsketchPlugin {
    int32_t     edge;    /* GLBSKETCH_PLUGIN_EDGE. The first, whatever comes after it. */
    int32_t     release; /* 0: built so that its times say little. */
    const char* name;    /* Which glbsketch it is, and how it was built. */

    void* (*readScene)(const void* glb, size_t size, size_t mostBytes, size_t mostTriangles, char* problem, size_t room);
    void (*dropScene)(void* scene);

    void* (*makeStop)(void); /* Null when there is no memory. */
    void (*askToStop)(void* stop); /* From any thread. */
    void (*dropStop)(void* stop);

    /* Null with an empty problem when it was asked to stop. */
    void* (*draw)(const void* scene, const GlbsketchPluginJob* job, void* stop, char* problem, size_t room);
    /* The bytes of one part, "ink" say, as glbsketch::Drawing has them, and how many; null when this version has no such part or it was not asked for. */
    const uint8_t* (*part)(const void* drawing, const char* name, size_t* size);
    int32_t (*isLit)(const void* drawing);
    void (*dropDrawing)(void* drawing);

    /* Of the inside, which not every version tells: 0 when this one does not, and then nothing below says anything. part() has "strays" and "slivers". */
    int32_t tellsInside;
    /* Milliseconds of "looking", "lines" or "pixels"; 0 when there is no such stage. */
    double (*stage)(const void* drawing, const char* name);
    /* As part(), and how many numbers: "distance", one to a pixel, or "facing", three. */
    const float* (*numbers)(const void* drawing, const char* name, size_t* size);
    /* At a pixel. 0 when nothing is there. */
    int32_t (*gapAt)(const void* scene, const GlbsketchPluginJob* job, int32_t x, int32_t y, GlbsketchPluginGap* gap);
} GlbsketchPlugin;

typedef const GlbsketchPlugin* (*GlbsketchPluginEntry)(void);

#ifdef __cplusplus
}
#endif

#endif /* GLBSKETCH_PLUGIN_H */
