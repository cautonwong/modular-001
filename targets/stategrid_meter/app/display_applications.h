#ifndef ND_TARGET_STATEGRID_METER_DISPLAY_APPLICATIONS_H
#define ND_TARGET_STATEGRID_METER_DISPLAY_APPLICATIONS_H

#include <stdint.h>

struct instance_t;
struct pipeline_t;
struct message_t;

void Display(struct instance_t *instance, struct pipeline_t *pipeline);
void Key_Display(struct instance_t *instance, struct pipeline_t *pipeline,
                 uint8_t ctr);
void AllDisplayLCD(struct instance_t *instance, struct pipeline_t *pipeline);
unsigned short display_oad_to_id(unsigned char *oad, unsigned char *oad_son,
                                 unsigned char Sequ, unsigned char len);
uint8_t display_id_to_oad(unsigned short id, unsigned char *oad);

#endif
