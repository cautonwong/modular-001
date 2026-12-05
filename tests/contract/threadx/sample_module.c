/* Contract-compile sample for the ThreadX Modules PIC/PID build flags.
 * Compiled (not run) by tools/checks/check_module_contracts.sh with
 * -fPIC -msingle-pic-base -mpic-register=r9. The extern table forces a PIC
 * relocation, so a dropped -fPIC produces a non-relocatable absolute access. */
extern const int nd_sample_table[4];

int nd_sample_module_call(unsigned long call_id, void *param)
{
    return nd_sample_table[call_id & 3u] + (param != 0);
}
