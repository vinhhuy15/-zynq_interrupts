#include <stdio.h>
#include "xparameters.h"
#include "xgpio.h"
#include "xscugic.h"
#include "xil_exception.h"
#include "xil_printf.h"

// ---- THÊM THƯ VIỆN CHO KHỐI AXI TIMER (MỚI Ở 2D) ----
#include "xtmrctr.h"
#include "xtmrctr_l.h" // Thư viện tầng thấp để xóa cờ ngắt Timer

#define XPAR_AXI_GPIO_1_DEVICE_ID XPAR_AXI_GPIO_1_BASEADDR
#define XPAR_AXI_GPIO_0_DEVICE_ID XPAR_AXI_GPIO_0_BASEADDR
#define XPAR_FABRIC_AXI_GPIO_0_IP2INTC_IRPT_INTR XPAR_FABRIC_AXI_GPIO_0_INTR

#undef XPAR_SCUGIC_SINGLE_DEVICE_ID
#define XPAR_SCUGIC_SINGLE_DEVICE_ID XPAR_XSCUGIC_0_BASEADDR

#define XTC_CSR_INT_OCCURRED_MASK 0x00000100

// ---- CẤU HÌNH CHO KHỐI TIMER MỚI THÊM Ở 2D ----
#define TIMER_DEVICE_ID XPAR_AXI_TIMER_0_BASEADDR

// Tự động nhận diện ID ngắt của Timer từ file xparameters.h mới cập nhật
#ifndef XPAR_FABRIC_AXI_TIMER_0_INTR
#ifdef XPAR_AXI_TIMER_0_INTERRUPTS
#define TIMER_INTR_ID XPAR_AXI_TIMER_0_INTERRUPTS
#else
#define TIMER_INTR_ID 30 // Cổng mặc định khi nối vào chân In1 của khối Concat
#endif
#else
#define TIMER_INTR_ID XPAR_FABRIC_AXI_TIMER_0_INTR
#endif

#define BUTTON_CHANNEL 1
#define LED_CHANNEL 1
#define RESET_VALUE 50000000 // Khoảng 0.5 giây đếm với xung 100MHz

// Khai báo các thực thể quản lý ngoại vi
XGpio Gpio_Buttons;
XGpio Gpio_Leds;
XScuGic INTCInst;
XTmrCtr TimerInstance; // Thực thể quản lý Timer mới

// Các biến đếm toàn cục
volatile u32 counter = 0;
volatile u32 timer_ticks = 0; // Biến đếm số lần Timer tràn

// Khai báo các hàm chức năng
int InterruptSystemSetup(XScuGic *XScuGicInstancePtr);
void BTN_Intr_Handler(void *InstancePtr);
void TMR_Intr_Handler(void *InstancePtr); // Hàm xử lý ngắt Timer mới

int main()
{
    int status;

    xil_printf("--- Bat dau chuong trinh 2D: Da ngat GPIO + Timer ---\r\n");

    // 1. Khởi tạo GPIO LED
    status = XGpio_Initialize(&Gpio_Leds, XPAR_AXI_GPIO_1_DEVICE_ID);
    if (status != XST_SUCCESS)
        return XST_FAILURE;
    XGpio_SetDataDirection(&Gpio_Leds, LED_CHANNEL, 0x00);
    XGpio_DiscreteWrite(&Gpio_Leds, LED_CHANNEL, 0x00);

    // 2. Khởi tạo GPIO Nút bấm
    status = XGpio_Initialize(&Gpio_Buttons, XPAR_AXI_GPIO_0_DEVICE_ID);
    if (status != XST_SUCCESS)
        return XST_FAILURE;
    XGpio_SetDataDirection(&Gpio_Buttons, BUTTON_CHANNEL, 0xFF);

    // 3. Khởi tạo và cấu hình khối AXI Timer (MỚI) [cite: 925]
    status = XTmrCtr_Initialize(&TimerInstance, TIMER_DEVICE_ID);
    if (status != XST_SUCCESS)
    {
        xil_printf("Loi: Khoi tao Timer that bai!\r\n");
        return XST_FAILURE;
    }
    // Thiết lập tùy chọn: Cho phép ngắt (INT) + Tự động nạp lại giá trị (AUTO_RELOAD) + Đếm lùi (DOWN_COUNT) [cite: 927]
    XTmrCtr_SetOptions(&TimerInstance, 0, XTC_INT_MODE_OPTION | XTC_AUTO_RELOAD_OPTION | XTC_DOWN_COUNT_OPTION);
    XTmrCtr_SetResetValue(&TimerInstance, 0, RESET_VALUE); // Nạp giá trị bắt đầu đếm [cite: 927]

    // 4. Thiết lập hệ thống ngắt chung (GIC)
    status = InterruptSystemSetup(&INTCInst);
    if (status != XST_SUCCESS)
        return XST_FAILURE;

    // 5. Kích hoạt ngắt trên khối GPIO Nút bấm
    XGpio_InterruptEnable(&Gpio_Buttons, BUTTON_CHANNEL);
    XGpio_InterruptGlobalEnable(&Gpio_Buttons);

    // 6. Cho phép khối Timer bắt đầu kích hoạt chạy đếm (MỚI) [cite: 925]
    XTmrCtr_Start(&TimerInstance, 0);

    xil_printf("He thong 2D Da san sang! Tu dong tang LED sau 3 lan Timer tran.\r\n");

    while (1)
    {
        // Vòng lặp vô tận đứng đợi ngắt từ Nút bấm hoặc Timer tác động [cite: 934]
    }

    return XST_SUCCESS;
}

// ---- HÀM CẤU HÌNH HỆ THỐNG ĐA NGẮT SỬ DỤNG KHỐI CONCAT ----
int InterruptSystemSetup(XScuGic *XScuGicInstancePtr)
{
    int status;
    XScuGic_Config *IntcConfig;

    IntcConfig = XScuGic_LookupConfig(XPAR_SCUGIC_SINGLE_DEVICE_ID);
    if (NULL == IntcConfig)
        return XST_FAILURE;

    status = XScuGic_CfgInitialize(XScuGicInstancePtr, IntcConfig, IntcConfig->CpuBaseAddress);
    if (status != XST_SUCCESS)
        return XST_FAILURE;

    Xil_ExceptionRegisterHandler(XIL_EXCEPTION_ID_INT,
                                 (Xil_ExceptionHandler)XScuGic_InterruptHandler,
                                 XScuGicInstancePtr);
    Xil_ExceptionEnable();

    // --- ĐĂNG KÝ NGUỒN NGẮT 1: Nút bấm (GPIO 0) ---
    status = XScuGic_Connect(XScuGicInstancePtr,
                             XPAR_FABRIC_AXI_GPIO_0_IP2INTC_IRPT_INTR,
                             (Xil_ExceptionHandler)BTN_Intr_Handler,
                             &Gpio_Buttons);
    if (status != XST_SUCCESS)
        return status;
    XScuGic_Enable(XScuGicInstancePtr, XPAR_FABRIC_AXI_GPIO_0_IP2INTC_IRPT_INTR);

    // --- ĐĂNG KÝ NGUỒN NGẮT 2: Bộ định thời (AXI Timer) (MỚI)  ---
    status = XScuGic_Connect(XScuGicInstancePtr,
                             TIMER_INTR_ID,
                             (Xil_ExceptionHandler)TMR_Intr_Handler,
                             &TimerInstance);
    if (status != XST_SUCCESS)
        return status;
    XScuGic_Enable(XScuGicInstancePtr, TIMER_INTR_ID);

    return XST_SUCCESS;
}

// ---- HÀM XỬ LÝ NGẮT KHI NHẤN NÚT (Giữ nguyên từ bài 2C) ----
void BTN_Intr_Handler(void *InstancePtr)
{
    XGpio *GpioPtr = (XGpio *)InstancePtr;
    u32 button_state = XGpio_DiscreteRead(GpioPtr, BUTTON_CHANNEL);

    if (button_state != 0)
    {
        counter++;
        if (counter > 255)
            counter = 0;
        XGpio_DiscreteWrite(&Gpio_Leds, LED_CHANNEL, counter);
        xil_printf("[NUT BAM INT] Da nhan nut! Counter: %d\r\n", counter);
    }
    XGpio_InterruptClear(GpioPtr, BUTTON_CHANNEL);
}

// ---- HÀM XỬ LÝ NGẮT TỰ ĐỘNG CỦA TIMER (MỚI TOÀN BỘ Ở 2D)  ----
void TMR_Intr_Handler(void *InstancePtr)
{
    XTmrCtr *TmrPtr = (XTmrCtr *)InstancePtr;

    // Kiểm tra xem có đúng là Timer số 0 đã đếm xong và phát ngắt không
    if (XTmrCtr_IsExpired(TmrPtr, 0))
    {
        timer_ticks++; // Tăng số lần tràn lên

        // Yêu cầu tài liệu: Đủ 3 lần Timer tràn thì mới được phép tăng counter
        if (timer_ticks >= 3)
        {
            counter++;
            if (counter > 255)
                counter = 0;

            XGpio_DiscreteWrite(&Gpio_Leds, LED_CHANNEL, counter); // Cập nhật ra LED [cite: 924]
            xil_printf("[TIMER INT] Tran du 3 lan! Tu dong tang Counter: %d\r\n", counter);

            timer_ticks = 0; // Reset lại bộ đếm số lần tràn
        }
        else
        {
            xil_printf("[TIMER INT] Timer vao ngat, lan tran thu: %d\r\n", timer_ticks);
            [cite:928]
        }

        // QUAN TRỌNG: Đọc thanh ghi trạng thái TCSR và ghi đè cờ để xóa trạng thái ngắt lột xác cho lần sau
        u32 ControlStatusReg = XTmrCtr_ReadReg(TmrPtr->BaseAddress, 0, XTC_TCSR_OFFSET);
        XTmrCtr_WriteReg(TmrPtr->BaseAddress, 0, XTC_TCSR_OFFSET, ControlStatusReg | XTC_CSR_INT_OCCURRED_MASK);
    }
}