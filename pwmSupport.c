#include <rtthread.h>
#include <rtdevice.h>

#define PWM_DEV_NAME    "pwm1" /* PWM设备名称 */
#define PWM_DEV_CHANNEL 4      /* PWM通道 */

struct rt_device_pwm *pwm_dev; /* PWM设备句柄 */

static int pwm_sample(int argc, char *argv[]) {
    rt_uint32_t period, pulse;

    period = 26316;       /* 周期为26us，频率为38KHz，单位为纳秒ns */
    pulse  = period /2 ; /* PWM脉冲宽度值，单位为纳秒ns,占空比为50% */


    /* 查找设备 */
    pwm_dev = (struct rt_device_pwm *)rt_device_find(PWM_DEV_NAME);
    if(pwm_dev == RT_NULL) {
        rt_kprintf("pwm sample run failed! can't find %s device!\n", PWM_DEV_NAME);
        return RT_ERROR;
    }

    /* 设置PWM周期和脉冲宽度默认值 */
    rt_pwm_set(pwm_dev, PWM_DEV_CHANNEL, period, pulse);
    /* 使能设备 */
    rt_pwm_enable(pwm_dev, PWM_DEV_CHANNEL);

    rt_kprintf("PB7 pwm1 ch4 38KHz 50% duty cycle out!\n");

    return 0;
}
/* 导出到 msh 命令列表中 */
MSH_CMD_EXPORT(pwm_sample, pwm sample);
