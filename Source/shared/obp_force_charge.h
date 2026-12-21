#ifndef OBP_FORCE_CHARGE_H
#define OBP_FORCE_CHARGE_H
#define OBP_FORCE_CHARGE_HELD 0x80u
#define OBP_FORCE_COMMAND_MASK 0x7fu
#define OBP_FORCE_CHARGE_MSEC 1200
#define OBP_FORCE_MIN_PERCENT 25
#define OBP_FORCE_FLASH_TAG 0x4f424643
static inline int OBP_ForceChargePercent(int elapsed)
{
    if (elapsed < 0) elapsed = 0;
    if (elapsed > OBP_FORCE_CHARGE_MSEC) elapsed = OBP_FORCE_CHARGE_MSEC;
    return OBP_FORCE_MIN_PERCENT + (100 - OBP_FORCE_MIN_PERCENT) * elapsed / OBP_FORCE_CHARGE_MSEC;
}
static inline int OBP_ForceChargeScale(int value, int percent)
{
    return (value * percent + 50) / 100;
}
static inline int OBP_ForceChargeEffectIndex(int percent)
{
    if (percent < 38) return 0;
    if (percent < 63) return 1;
    if (percent < 88) return 2;
    return 3;
}
#endif
