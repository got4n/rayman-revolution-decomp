#include "common.h"

#include "GLI/GLI.h"

#include "renderware.h"
#include "FMN/FMN.h"
#include "TMR/TMR.h"

void* memset(void* s, s32 c, s32 n);
char* strcpy(char* dst, const char* src);
char* strupr(char* s);
void* RwRasterPushContext(RwRaster* raster);
void RwRasterRenderScaled(RwRaster* raster, ScreenRect* rect);
void RwRasterPopContext(void);

#ifdef VERSION_JPN
#include "GLI/GLD.h"

/* Set until the "ubisoft" logo has faded in once. */
extern s32 inv_VIG_bUbisoftLogoFade;

void GLI_vDisplayFrame(MTH3D_tdstVector_* topLeft, MTH3D_tdstVector_* bottomRight, f32 alpha, f32 luminance,
                       GLD_tdstViewportAttributes_* viewport);
s32 strcmp(const char* a, const char* b);

/* The logos fade in from black over 94 frames and, except "rayman_0",
 * fade out over 60 after a while. */
void inv_VIG_fn_vDisplayStartupImage(const char* name, s32 width, s32 height, u8 flip)
{
    RwRGBA clearColor;
    char path[0x40];
    GLD_tdstViewportAttributes_ viewport;
    RwRaster* raster;
    s32 i;
    s32 steps;

    memset(&clearColor, 0, sizeof(clearColor));
    clearColor.alpha = 0xFF;
    strcpy(path, name);
    strupr(path);
    FMN_ConvertPathUnix2Dos(path);
    raster = RwRasterCreate(0x200, 0x100, 0x20, 0x504);
    inv_RW3_fn_vLoadVignetteRaster(raster, path);
    if ((strcmp(name, "ubisoft") == 0 && inv_VIG_bUbisoftLogoFade) || strcmp(name, "rw") == 0 ||
        strcmp(name, "rayman_0") == 0) {
        if (strcmp(name, "ubisoft") == 0) {
            inv_VIG_bUbisoftLogoFade = 0;
        }
        viewport.values.dwWidth = 640;
        viewport.values.dwHeight = 448;
        if (flip == 1) {
            steps = 93;
            for (i = steps; i >= 0; i--) {
                MTH3D_tdstVector_ topLeft;
                MTH3D_tdstVector_ bottomRight;
                ScreenRect rect;
                f32 alpha = (f32) i * 255.0f / steps;

                topLeft.xX = 0.0f;
                topLeft.xY = 0.0f;
                topLeft.xZ = 0.0f;
                bottomRight.xX = 100.0f;
                bottomRight.xY = 100.0f;
                bottomRight.xZ = 0.0f;
                RwCameraClear(inv_GLI_currentCamera, &clearColor, 3);
                RwCameraBeginUpdate(inv_GLI_currentCamera);
                if (RwRasterPushContext(RwCameraGetRaster(inv_GLI_currentCamera)) != NULL) {
                    rect.x = 0;
                    rect.y = 0;
                    rect.width = 640;
                    rect.height = 448;
                    RwRasterRenderScaled(raster, &rect);
                    RwRasterPopContext();
                }
                GLI_vDisplayFrame(&topLeft, &bottomRight, alpha, 0.0f, &viewport);
                inv_GLI_fn_vRenderPrepared2DRectangle();
                RwCameraEndUpdate(inv_GLI_currentCamera);
                RwCameraShowRaster(inv_GLI_currentCamera, NULL, 0);
            }
            if (strcmp(name, "rayman_0") != 0) {
                fn_vTimerWait(350);
                for (i = 0; i < 60; i++) {
                    MTH3D_tdstVector_ topLeft;
                    MTH3D_tdstVector_ bottomRight;
                    ScreenRect rect;
                    f32 alpha = (f32) i * 255.0f / 59.0f;

                    topLeft.xX = 0.0f;
                    topLeft.xY = 0.0f;
                    topLeft.xZ = 0.0f;
                    bottomRight.xX = 100.0f;
                    bottomRight.xY = 100.0f;
                    bottomRight.xZ = 0.0f;
                    RwCameraClear(inv_GLI_currentCamera, &clearColor, 3);
                    RwCameraBeginUpdate(inv_GLI_currentCamera);
                    if (RwRasterPushContext(RwCameraGetRaster(inv_GLI_currentCamera)) != NULL) {
                        rect.x = 0;
                        rect.y = 0;
                        rect.width = 640;
                        rect.height = 448;
                        RwRasterRenderScaled(raster, &rect);
                        RwRasterPopContext();
                    }
                    GLI_vDisplayFrame(&topLeft, &bottomRight, alpha, 0.0f, &viewport);
                    inv_GLI_fn_vRenderPrepared2DRectangle();
                    RwCameraEndUpdate(inv_GLI_currentCamera);
                    RwCameraShowRaster(inv_GLI_currentCamera, NULL, 0);
                }
            }
        }
        fn_vTimerWait(50);
    } else {
        ScreenRect rect;

        if (flip == 1)
            RwCameraClear(inv_GLI_currentCamera, &clearColor, 3);
        if (RwRasterPushContext(RwCameraGetRaster(inv_GLI_currentCamera)) != NULL) {
            if (name[0] == 'm' && name[1] == 'c' && name[2] == '_') {
                /* the memory card screens are a 512x256 box */
                rect.x = 0x40;
                rect.y = 0xC0;
                rect.width = 0x200;
                rect.height = 0x100;
            } else {
                rect.x = 0;
                rect.y = 0;
                rect.width = width;
                rect.height = height;
            }
            RwRasterRenderScaled(raster, &rect);
            RwRasterPopContext();
        }
        if (flip == 1)
            RwCameraShowRaster(inv_GLI_currentCamera, NULL, 0);
        fn_vTimerWait(50);
    }
    RwRasterDestroy(raster);
}
#else
void inv_VIG_fn_vDisplayStartupImage(const char* name, s32 width, s32 height, u8 flip)
{
    RwRGBA clearColor;
    char path[0x40];
    ScreenRect rect;
    RwRaster* raster;

    memset(&clearColor, 0, sizeof(clearColor));
    clearColor.alpha = 0xFF;
    strcpy(path, name);
    strupr(path);
    FMN_ConvertPathUnix2Dos(path);
    raster = RwRasterCreate(0x200, 0x100, 0x20, 0x504);
    inv_RW3_fn_vLoadVignetteRaster(raster, path);
    if (flip == 1)
        RwCameraClear(inv_GLI_currentCamera, &clearColor, 3);
    if (RwRasterPushContext(RwCameraGetRaster(inv_GLI_currentCamera)) != NULL) {
        rect.x = 0;
        rect.y = 0;
        rect.width = width;
        rect.height = height;
        RwRasterRenderScaled(raster, &rect);
        RwRasterPopContext();
    }
    if (flip == 1)
        RwCameraShowRaster(inv_GLI_currentCamera, NULL, 0);
    fn_vTimerWait(50);
    RwRasterDestroy(raster);
}
#endif

void func_00153550(void)
{
    RwCameraShowRaster(inv_GLI_currentCamera, NULL, 0);
}
