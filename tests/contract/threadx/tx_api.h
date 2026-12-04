#ifndef ND_CONTRACT_THREADX_TX_API_H
#define ND_CONTRACT_THREADX_TX_API_H

/* Minimal ThreadX native-API surface for contract compilation only. The real
 * kernel ships under infra/third_party; this stub fixes the names and types
 * the module glue calls so a missing kernel is a syntax error, not a silent
 * drift. */
typedef unsigned long ULONG;
typedef unsigned int UINT;
typedef char CHAR;
typedef void VOID;

#define TX_SUCCESS 0u

#endif /* ND_CONTRACT_THREADX_TX_API_H */
