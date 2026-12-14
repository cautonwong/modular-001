#include "soc.h"

#include "rn8615_regs.h"

static volatile uint32_t *system_reg(uint32_t offset)
{
    return nd_rn8615_reg32(ND_RN8615_SYSTEM_BASE, offset);
}

int nd_rn8615_core1_release(void)
{
#if defined(ND_RN8615_CORE1)
    return -1;
#else
    volatile uint32_t *psw = system_reg(ND_RN8615_SYS_PSW1);
    uint32_t reset;

    *psw = ND_RN8615_SYS_PSW_UNLOCK;
    *system_reg(ND_RN8615_SYS_CORE1_CKE) = ND_RN8615_SYS_CORE1_CKE_OPEN;
    *system_reg(ND_RN8615_SYS_RST_STOP_CTRL) = 0u;
    reset = *system_reg(ND_RN8615_SYS_RST_CTRL);
    *psw = 0u;
    /* The release sequence from docs/evidence 20261124 expects CORE0T1_RST_EN
     * to leave 0x82F3; that field is the observable done condition. */
    return (reset & 0xFFFFu) == 0x82F3u ? -1 : 0;
#endif
}

int nd_rn8615_core1_hold(void)
{
#if defined(ND_RN8615_CORE1)
    return -1;
#else
    volatile uint32_t *psw = system_reg(ND_RN8615_SYS_PSW1);

    *psw = ND_RN8615_SYS_PSW_UNLOCK;
    *system_reg(ND_RN8615_SYS_RST_STOP_CTRL) = 0x87A3u;
    *system_reg(ND_RN8615_SYS_CORE1_CKE) = 0x675Au;
    *psw = 0u;
    return 0;
#endif
}

static volatile uint32_t *mailbox_csr(void)
{
    return nd_rn8615_reg32(ND_RN8615_MAILBOX_BASE, ND_RN8615_MBX_CSR);
}

int nd_rn8615_mailbox_core1_link(void)
{
#if !defined(ND_RN8615_CORE1)
    return -1;
#else
    volatile uint32_t *csr = mailbox_csr();

    if ((*csr & ND_RN8615_MBX_CSR_LINK) != 0u) {
        return 0;
    }
    if ((*csr & ND_RN8615_MBX_CSR_UNLINK) == 0u) {
        return -1;
    }
    *nd_rn8615_reg32(ND_RN8615_MAILBOX_BASE, ND_RN8615_MBX_KEY1) =
        ND_RN8615_MBX_KEY1_VALUE;
    *csr = ND_RN8615_MBX_CSR_LINK;
    return (*csr & ND_RN8615_MBX_CSR_LINK) != 0u ? 0 : -1;
#endif
}

int nd_rn8615_mailbox_linked(void)
{
    return (*mailbox_csr() & ND_RN8615_MBX_CSR_LINK) != 0u;
}

/* Core 0 -> Core 1 doorbell: OUT_FULL. Core 1 -> Core 0: IN_FULL. The peer
 * clears a bit by writing the same bit, per manual 8.7.1. */
void nd_rn8615_mailbox_core0_post(void)
{
    *mailbox_csr() = ND_RN8615_MBX_CSR_OUT_FULL;
}

void nd_rn8615_mailbox_core1_post(void)
{
    /* Re-assert LINK: a plain register write would also write the link bit
     * back as zero. */
    *mailbox_csr() = ND_RN8615_MBX_CSR_LINK | ND_RN8615_MBX_CSR_IN_FULL;
}

int nd_rn8615_mailbox_core0_pending(void)
{
    return (*mailbox_csr() & ND_RN8615_MBX_CSR_IN_FULL) != 0u;
}

int nd_rn8615_mailbox_core1_pending(void)
{
    return (*mailbox_csr() & ND_RN8615_MBX_CSR_OUT_FULL) != 0u;
}

void nd_rn8615_mailbox_core0_ack(void)
{
    *mailbox_csr() = ND_RN8615_MBX_CSR_IN_FULL;
}

void nd_rn8615_mailbox_core1_ack(void)
{
    *mailbox_csr() = ND_RN8615_MBX_CSR_LINK | ND_RN8615_MBX_CSR_OUT_FULL;
}
