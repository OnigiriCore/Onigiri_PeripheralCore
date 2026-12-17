#include <xc.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "ck_board.h"
#include "ck_platform.h"
#include "mcu_hal/pwm.h"
#ifndef CK_PWM_TEST_HOOK
#define CK_PWM_TEST_HOOK(event) ((void)(event))
#endif
#define CK_PWM_HOOK_UPDATE 10u
static bool s_open,s_running;
static mcu_hal_pwm_config_t s_cfg;
static mcu_hal_pwm_actual_t s_actual;
static const mcu_hal_pwm_constraints_t s_constraints={CK_FCY_HZ,2u,65535u,{1u},1u,true,true};
static mcu_hal_status_t poll_deadline(const mcu_hal_deadline_t *deadline)
{
    bool expired = false;
    mcu_hal_status_t status;
    if (!ck_hal_platform_is_ready()) return MCU_HAL_ESTATE;
    status = mcu_hal_deadline_expired(deadline, &expired);
    return status != MCU_HAL_OK ? status : (expired ? MCU_HAL_ETIMEOUT : MCU_HAL_OK);
}
static bool active_level(void){return s_cfg.polarity==MCU_HAL_PWM_POLARITY_ACTIVE_HIGH;}
static void safe_output(void){bool l=active_level();PG1CONLbits.ON=0u;if(s_cfg.stop_state==MCU_HAL_PWM_STOP_HIGH_IMPEDANCE){PG1IOCONHbits.PENH=0u;PG1IOCONLbits.OVRENH=0u;return;}if(s_cfg.stop_state==MCU_HAL_PWM_STOP_INACTIVE)l=!l;PG1IOCONLbits.OVRDAT=l?2u:0u;PG1IOCONLbits.OVRENH=1u;PG1IOCONHbits.PENH=1u;}
static void fault_close(void){safe_output();s_open=false;s_running=false;}
mcu_hal_status_t mcu_hal_pwm_open(uint8_t i,uint8_t c,const mcu_hal_pwm_config_t*cfg,mcu_hal_pwm_actual_t*a){mcu_hal_pwm_actual_t p;mcu_hal_status_t s;if(i||c||cfg==NULL)return MCU_HAL_EINVAL;if(s_open)return MCU_HAL_EBUSY;if(!ck_hal_platform_is_ready()||!mcu_hal_time_is_bound())return MCU_HAL_ESTATE;s=mcu_hal_pwm_quantize(cfg,&s_constraints,&p);if(s!=MCU_HAL_OK)return s;PG1CONL=0u;PG1CONH=0u;PG1STAT=0u;PG1IOCONL=0u;PG1IOCONH=0u;PG1CONLbits.MODSEL=cfg->alignment==MCU_HAL_PWM_ALIGNMENT_CENTER?4u:0u;PG1CONHbits.UPDMOD=0u;PG1IOCONLbits.OSYNC=0u;PG1IOCONHbits.POLH=cfg->polarity==MCU_HAL_PWM_POLARITY_ACTIVE_LOW?1u:0u;PG1PER=(uint16_t)p.period_ticks;PG1DC=(uint16_t)p.compare_ticks;s_cfg=*cfg;s_actual=p;s_open=true;s_running=false;safe_output();if(a)*a=s_actual;return MCU_HAL_OK;}
mcu_hal_status_t mcu_hal_pwm_start(uint8_t i,uint8_t c){if(i||c)return MCU_HAL_EINVAL;if(!s_open)return MCU_HAL_ESTATE;PG1IOCONLbits.OVRENH=0u;PG1IOCONHbits.PENH=1u;PG1CONLbits.ON=1u;s_running=true;return MCU_HAL_OK;}
mcu_hal_status_t mcu_hal_pwm_set_duty(uint8_t i,uint8_t c,uint32_t d,mcu_hal_pwm_actual_t*a){mcu_hal_pwm_config_t cfg;mcu_hal_pwm_actual_t p;mcu_hal_deadline_t dl;mcu_hal_status_t s;if(i||c||d>MCU_HAL_PWM_DUTY_SCALE_PPM)return MCU_HAL_EINVAL;if(!s_open)return MCU_HAL_ESTATE;cfg=s_cfg;cfg.duty_ppm=d;s=mcu_hal_pwm_quantize(&cfg,&s_constraints,&p);if(s!=MCU_HAL_OK)return s;PG1DC=(uint16_t)p.compare_ticks;if(s_running){s=mcu_hal_deadline_start(&dl,s_cfg.timeout_ticks);if(s!=MCU_HAL_OK){fault_close();return s;}PG1STATbits.UPDREQ=1u;CK_PWM_TEST_HOOK(CK_PWM_HOOK_UPDATE);while(PG1STATbits.UPDREQ){s=poll_deadline(&dl);if(s!=MCU_HAL_OK){fault_close();return s;}}}s_cfg=cfg;s_actual=p;if(a)*a=s_actual;return MCU_HAL_OK;}
mcu_hal_status_t mcu_hal_pwm_stop(uint8_t i,uint8_t c){if(i||c)return MCU_HAL_EINVAL;if(!s_open)return MCU_HAL_ESTATE;safe_output();s_running=false;return MCU_HAL_OK;}
void mcu_hal_pwm_close(uint8_t i,uint8_t c){if(i==0u&&c==0u&&s_open){safe_output();s_open=false;s_running=false;}}
