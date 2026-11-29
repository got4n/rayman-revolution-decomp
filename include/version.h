#ifndef REVO_VERSION_H
#define REVO_VERSION_H

/* configure.py --version defines exactly one of VERSION_USA, VERSION_PAL, VERSION_JPN, VERSION_KOR. */
#if !defined(VERSION_USA) && !defined(VERSION_PAL) && !defined(VERSION_JPN) && !defined(VERSION_KOR)
#define VERSION_USA
#endif

#ifdef VERSION_PAL
/* Memory card directory prefix: the product code of the disc. */
#define REVO_PRODUCT_DIRECTORY "BESLES-50044"
/* Appended to the data version string. */
#define REVO_VIDEO_STANDARD " PAL"
/* Display refresh rate given to the rasterizer. */
#define REVO_FRAME_RATE 50.0f
#else
/* NTSC builds: the Korean executable is the USA one with its own product code. */
#if defined(VERSION_KOR)
#define REVO_PRODUCT_DIRECTORY "BKSLPM-67519"
#elif defined(VERSION_JPN)
#define REVO_PRODUCT_DIRECTORY "BISLPS-25029"
#else
#define REVO_PRODUCT_DIRECTORY "BASLUS-20138"
#endif
#define REVO_VIDEO_STANDARD " NTSC"
#define REVO_FRAME_RATE 60.0f
#endif

/* Root of the source tree the build was made from; the sound code passes
 * __FILE__-style paths to its thread tracer. */
#ifdef VERSION_JPN
#define REVO_SOURCE_ROOT "/home/jliard/rm2/cpa"
#else
#define REVO_SOURCE_ROOT "/home/ps2/last_version/dev/cpa"
#endif

#endif
