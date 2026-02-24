#include <rtconfig.h>
#include <rtthread.h>
#include <rtdevice.h>



//#define IR_USART_NAME "uart4"
//#define IR_PWM_NAME   "pwm1"
//#define IR_PWM_CHAN   4

#define IR_UART         IR_USART_NAME
#define IR_PWM          IR_PWM_NAME 
#define IR_PWM_CHANNEL  IR_PWM_CHAN     

static rt_device_t          serial;    /* 串口设备句柄 */
static struct rt_device_pwm *pwmDev;   /* PWM设备句柄 */
static struct rt_semaphore  *rxSem;    /* 用于接收消息的信号量 */
static struct rt_semaphore  *endSem;   /* 用于接收消息的信号量 */
static rt_timer_t idleCaptureTimer;    /* 用于接收消息的抓空闲 */
rt_uint8_t bufRx[32];
rt_size_t  bufRxIdx = 0;

void dump_data(char *name, const unsigned char *data, unsigned int total_len) {      
    rt_kprintf("%s ", name);      
    rt_kprintf("[%d]\r\n", total_len);      
    unsigned int i;      
    for(i = 0; i < total_len; i++)    {      
        rt_kprintf("0X%02X ", data[i]);      
        if(i % 16 == 15)   {      
            rt_kprintf("\n");      
        }      
    }      
    rt_kprintf("\r\n");      
} 

static int pwm_init(void) {
    rt_uint32_t period, pulse;
    period = 26316;      /* 周期为26us，频率为38KHz，单位为纳秒ns */
    pulse  = period / 3; /* PWM脉冲宽度值，单位为纳秒ns,占空比为1/3 */


    pwmDev = (struct rt_device_pwm *)rt_device_find(IR_PWM);
    if(pwmDev == RT_NULL) {
        rt_kprintf("pwm sample run failed! can't find %s device!\n", IR_PWM);
        return RT_ERROR;
    }

    /* 设置PWM周期和脉冲宽度默认值 */
    rt_pwm_set(pwmDev, IR_PWM_CHANNEL, period, pulse);

    //rt_pwm_enable(pwmDev, IR_PWM_CHANNEL);//封装到demo_ir_send
    rt_kprintf("PB7 pwm1 ch4 38KHz 33% duty cycle out!\n");

    return RT_EOK;
}

/***********************************串口单字节**********************************/
rt_err_t usartRx_callback(rt_device_t dev, rt_size_t size) {
    rt_timer_stop(idleCaptureTimer);
    rt_sem_release(rxSem);
    return RT_EOK;
}

void thread_rx_one_entry(void* parameter) {
    rt_uint8_t ch;
    while(1) {
        if(rt_sem_take(rxSem, RT_WAITING_FOREVER) == RT_EOK) {
            while(rt_device_read(serial, 0, &ch, 1) == 1) {
                if(bufRxIdx < sizeof(bufRx)) {
                    bufRx[bufRxIdx++] = ch;
                }
            }
            rt_timer_start(idleCaptureTimer);
        }
    }
}

/***********************************串口空闲**********************************/
void timeout_callback(void *parameter) {
    rt_timer_stop(idleCaptureTimer);
    rt_sem_release(endSem);
}

void easy_data_parsing(rt_uint8_t *data, rt_uint8_t len){
    dump_data("RX ",data,len);
}

void thread_rx_all_entry(void* parameter) {
    while(1) {
        rt_sem_take(endSem, RT_WAITING_FOREVER);
        easy_data_parsing(bufRx, bufRxIdx);
        bufRxIdx = 0;
    }
}


int ir_hw_init(void) {

    serial = rt_device_find(IR_UART);
    if(serial== RT_NULL) {
        rt_kprintf("Find %s failed!\n", IR_UART);
        return RT_ERROR;
    }


    struct serial_configure mycfg = {
        BAUD_RATE_2400,             /* 2400 bits/s */
        DATA_BITS_8,                /* 8 databits */
        STOP_BITS_1,                /* 1 stopbit */
        PARITY_NONE,                /* No parity  */
        BIT_ORDER_LSB,              /* LSB first sent */
        NRZ_NORMAL,                 /* Normal mode */
        RT_SERIAL_RB_BUFSZ,         /* Buffer size */
        RT_SERIAL_FLOWCONTROL_NONE, /* Off flowcontrol */
        0
    };
    rt_device_control(serial, RT_DEVICE_CTRL_CONFIG, &mycfg);


    if(rt_device_open(serial, RT_DEVICE_FLAG_INT_RX) != RT_EOK) {
        rt_kprintf("Open %s failed!\n", serial);
        return -RT_ERROR;
    }

    rt_device_set_rx_indicate(serial, usartRx_callback);

    rxSem = rt_sem_create("SemOne", 0, RT_IPC_FLAG_FIFO);
    endSem = rt_sem_create("bleAll", 0, RT_IPC_FLAG_FIFO);
    if ((rxSem == RT_NULL) || (endSem == RT_NULL)) {
        rt_kprintf("Create ir_sem failed!\n");
        return -RT_ERROR;
    }
	
#define TIMER_DELAY_MS 20//把空闲超时改到 20~30 ms（远大于字节间隔即可）

    idleCaptureTimer = rt_timer_create("timer1ms",         
                                      timeout_callback, 
                                      RT_NULL,            
                                      TIMER_DELAY_MS,     
                                      RT_TIMER_FLAG_ONE_SHOT); // 单次模式
    if (idleCaptureTimer == RT_NULL) {
        rt_kprintf("idleCaptureTimer rt_timer_create fail\n");
        return -RT_ERROR;
    }


    rt_thread_t tid = rt_thread_create("threadOne",
                                       thread_rx_one_entry,
                                       RT_NULL,
                                       1024,  
                                       15,   
                                       10);  
    if (tid != RT_NULL) {
        rt_thread_startup(tid);
    } else {
        rt_kprintf("Create threadOne failed!\n");
        return -RT_ERROR;
    }
    tid = rt_thread_create("threadAll",
                           thread_rx_all_entry,
                           RT_NULL,
                           1024,
                           15,
                           10);
    if(tid != RT_NULL) {
        rt_thread_startup(tid);
    } else {
        rt_kprintf("Create threadAll failed!\n");
        return -RT_ERROR;
    }	
	
	
    /* 初始化PWM */
    pwm_init();

    rt_kprintf("ir_hw_init  done!\n");


    return 0;
}


MSH_CMD_EXPORT(ir_hw_init, ir_hw_init);



/***********************************封装发送函数**********************************/
static void demo_ir_send(void) {
    char     str[] = "hello World\r\n";

    rt_pwm_enable(pwmDev, IR_PWM_CHANNEL);
    rt_device_write(serial, 0, str, (sizeof(str) - 1));
    rt_thread_delay(80);
    rt_pwm_disable(pwmDev, IR_PWM_CHANNEL);

}

MSH_CMD_EXPORT(demo_ir_send, demo_ir_send);

