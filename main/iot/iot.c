#include "iot.h"

static char * descriptor = 
#include "descriptor.txt"
;

static char * device_sta = 
#include "status.txt"
;

char * get_device_descriptor(void){
    return descriptor;
}

char * get_device_status(void){
    return device_sta;
}
