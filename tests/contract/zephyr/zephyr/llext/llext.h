#ifndef ND_CONTRACT_ZEPHYR_LLEXT_H
#define ND_CONTRACT_ZEPHYR_LLEXT_H

/* Minimal Zephyr LLEXT surface for contract compilation only. */
struct llext {
    unsigned long id;
};

struct llext_load_param {
    int relocate;
};

#define LLEXT_LOAD_PARAM_DEFAULT { 1 }

int llext_load(struct llext *extension, const char *name,
               const struct llext_load_param *param);
int llext_unload(struct llext *extension);

#endif /* ND_CONTRACT_ZEPHYR_LLEXT_H */
