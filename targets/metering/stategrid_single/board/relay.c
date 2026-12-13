#include "targets/metering/stategrid_single/board/time_link_instance.h"

#include <stdbool.h>
#include <stdint.h>

#include "infra/soc/v85xxp/v8500/time_link.h"
#include "targets/metering/stategrid_single/board/relay_pins.h"

#define   RELAY_PLUSE_WD  8



static uint8_t shut_pluse_driver(void *ptr)
{
    nd_relay_on_pulse(0);
    nd_relay_off_pulse(0);
    
    //(void*)ptr;
    
    return 0;
}




uint8_t Magnetic_hold_relay_Init(void)
{
   struct tm_list_init_t tm;

   tm.timeout = RELAY_PLUSE_WD;
   tm.tickpara = 0;
   tm.tickfunc = shut_pluse_driver;
   tm.tm_id = RELAY_TM;
   tm.stoped = true;
   
   ndv_timer_create(&ndv_time_link_instance, &tm);
   
   return true;
}


uint8_t Magnetic_hold_relay_connect(void)
{
    
    nd_relay_on_pulse(1);
    
    ndv_timer_start_one(&ndv_time_link_instance, RELAY_TM, RELAY_PLUSE_WD);
    
    return true;
}



uint8_t Magnetic_hold_relay_disconnect(void)
{
    nd_relay_off_pulse(1);
  
    ndv_timer_start_one(&ndv_time_link_instance, RELAY_TM, RELAY_PLUSE_WD);
    
    return true;
}





/** @} */