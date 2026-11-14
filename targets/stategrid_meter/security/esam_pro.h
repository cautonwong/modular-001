#ifndef ND_TARGET_STATEGRID_SECURITY_ESAM_PRO_H
#define ND_TARGET_STATEGRID_SECURITY_ESAM_PRO_H

struct instance_t;

int esam_pro_handle(struct instance_t *instance, int fd, int request,
                    void *param);

#endif
