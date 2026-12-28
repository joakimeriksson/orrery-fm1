/* SPDX-License-Identifier: GPL-3.0-only */
#include <assert.h>
#include "glimt/smk_ribbon.h"
int main(void)
{
    smk_ribbon_t r = {0};
    assert(!smk_wheel(0) && smk_wheel(4096) == 3*256 && smk_wheel(-2048) == -192);
    assert(smk_wheel(8191) == 3072 && smk_wheel(-8192) == -3072);
    for (int i = -8191; i <= 8191; ++i) assert(smk_wheel(i) >= smk_wheel(i-1));
    for (int i = 0; i < 8; ++i) smk_finger(&r,i,1);
    smk_finger(&r,0,1);
    assert(r.count == 8 && smk_target(&r) == -3072);
    smk_finger(&r,3,0);
    assert(smk_target(&r) == -3072);
    smk_finger(&r,0,0);
    assert(smk_target(&r) == 3072);
    r.wheel = -768;
    assert(smk_target(&r) == 2304);
    for (int i = 0; i < 8; ++i) smk_finger(&r,i,0);
    assert(!r.count && smk_target(&r) == -768);
    int32_t p = 0;
    for (int i = 0; i < 24; ++i) p = smk_slide(p,-3072,128);
    assert(p == -12*65536);
    for (int i = 0; i < 62; ++i) p = smk_slide(p,0,128);
    assert(p < 0 && smk_slide(p,0,128) == 0);
    return 0;
}
