#include <psp2/kernel/processmgr.h>
#include <psp2/ctrl.h>

int main(int argc, char *argv[]) {
    SceCtrlData pad;
    sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG);

    while (1) {
        sceCtrlPeekBufferPositive(0, &pad, 1);
        if (pad.buttons & SCE_CTRL_START) {
            break;
        }
        sceKernelDelayThread(16 * 1000);
    }

    sceKernelExitProcess(0);
    return 0;
}
