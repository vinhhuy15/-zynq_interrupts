#include <stdio.h>
#include "xparameters.h"
#include "xgpio.h"
#include "xscugic.h"
#include "xil_exception.h"
#include "xil_printf.h"

// ---- ĐỊNH NGHĨA ID PHẦN CỨNG (Tra cứu từ xparameters.h) ----
#define BUTTONS_DEVICE_ID XPAR_AXI_GPIO_0_DEVICE_ID                // Khối GPIO_0 (Nút bấm)
#define LEDS_DEVICE_ID XPAR_AXI_GPIO_1_DEVICE_ID                   // Khối GPIO_1 (LED)
#define INTC_DEVICE_ID XPAR_SCUGIC_SINGLE_DEVICE_ID                // Bộ quản lý ngắt GIC
#define INTC_GPIO_INTR_ID XPAR_FABRIC_AXI_GPIO_0_IP2INTC_IRPT_INTR // Kênh ngắt của GPIO_0

#define BUTTON_CHANNEL 1
#define LED_CHANNEL 1

// Khai báo các thực thể quản lý ngoại vi
XGpio Gpio_Buttons;
XGpio Gpio_Leds;
XScuGic IntcInstance;

// Biến đếm toàn cục (dùng volatile để tối ưu hóa trong hàm ngắt)
volatile u32 counter = 0;

// ---- KHAI BÁO CÁC HÀM CHỨC NĂNG ----
int InterruptSystemSetup(XScuGic *XScuGicInstancePtr);
void BTN_Intr_Handler(void *InstancePtr);

int main()
{
    int status;

    xil_printf("--- Bat dau chuong trinh Demo Ngat Zynq ---\r\n");

    // 1. Khởi tạo khối GPIO Đèn LED (axi_gpio_1)
    status = XGpio_Initialize(&Gpio_Leds, LEDS_DEVICE_ID);
    if (status != XST_SUCCESS)
    {
        xil_printf("Loi: Khong the khoi tao GPIO LED\r\n");
        return XST_FAILURE;
    }
    XGpio_SetDataDirection(&Gpio_Leds, LED_CHANNEL, 0x00); // 0x00 = Tất cả là Output
    XGpio_DiscreteWrite(&Gpio_Leds, LED_CHANNEL, 0x00);    // Tắt hết LED ban đầu

    // 2. Khởi tạo khối GPIO Nút bấm (axi_gpio_0)
    status = XGpio_Initialize(&Gpio_Buttons, BUTTONS_DEVICE_ID);
    if (status != XST_SUCCESS)
    {
        xil_printf("Loi: Khong the khoi tao GPIO Nut bam\r\n");
        return XST_FAILURE;
    }
    XGpio_SetDataDirection(&Gpio_Buttons, BUTTON_CHANNEL, 0xFF); // 0xFF = Tất cả là Input

    // 3. Thiết lập hệ thống ngắt chung (GIC)
    status = InterruptSystemSetup(&IntcInstance);
    if (status != XST_SUCCESS)
    {
        xil_printf("Loi: Thiet lap he thong ngat that bai\r\n");
        return XST_FAILURE;
    }

    // 4. Kích hoạt ngắt riêng cho khối GPIO Nút bấm
    XGpio_InterruptEnable(&Gpio_Buttons, BUTTON_CHANNEL); // Bật ngắt cho kênh 1
    XGpio_InterruptGlobalEnable(&Gpio_Buttons);           // Bật ngắt toàn cục cho khối GPIO này

    xil_printf("He thong san sang! Hay nhan nut tren Kit hoac chay simulator.\r\n");

    // Vòng lặp vô tận (CPU đứng đợi ngắt xảy ra)
    while (1)
    {
        // Không làm gì cả, mọi việc xử lý tăng số đã có Hàm Ngắt lo
    }

    return XST_SUCCESS;
}

// ---- HÀM CẤU HÌNH HỆ THỐNG NGẮT ----
int InterruptSystemSetup(XScuGic *XScuGicInstancePtr)
{
    int status;
    XScuGic_Config *IntcConfig;

    // Tra cứu cấu hình GIC
    IntcConfig = XScuGic_LookupConfig(INTC_DEVICE_ID);
    if (NULL == IntcConfig)
    {
        return XST_FAILURE;
    }

    // Khởi tạo bộ quản lý ngắt
    status = XScuGic_CfgInitialize(XScuGicInstancePtr, IntcConfig, IntcConfig->CpuBaseAddress);
    if (status != XST_SUCCESS)
    {
        return XST_FAILURE;
    }

    // Đăng ký hàm quản lý ngắt của ngoại vi vào lõi CPU ARM
    Xil_ExceptionRegisterHandler(XIL_EXCEPTION_ID_INT,
                                 (Xil_ExceptionHandler)XScuGic_InterruptHandler,
                                 XScuGicInstancePtr);
    Xil_ExceptionEnable(); // Kích hoạt Exception ngoại vi trên CPU

    // Liên kết chân ngắt phần cứng (INTC_GPIO_INTR_ID) với Hàm xử lý ngắt trong phần mềm (BTN_Intr_Handler)
    status = XScuGic_Connect(XScuGicInstancePtr,
                             INTC_GPIO_INTR_ID,
                             (Xil_ExceptionHandler)BTN_Intr_Handler,
                             (void *)&Gpio_Buttons);
    if (status != XST_SUCCESS)
    {
        return status;
    }

    // Kích hoạt cổng ngắt cụ thể này trên bộ GIC
    XScuGic_Enable(XScuGicInstancePtr, INTC_GPIO_INTR_ID);

    return XST_SUCCESS;
}

// ---- HÀM XỬ LÝ NGẮT KHI NHẤN NÚT (INTERRUPT HANDLER) ----
void BTN_Intr_Handler(void *InstancePtr)
{
    XGpio *GpioPtr = (XGpio *)InstancePtr;
    u32 button_state;

    // Đọc trạng thái xem nút nào đang được nhấn
    button_state = XGpio_DiscreteRead(GpioPtr, BUTTON_CHANNEL);

    // Kiểm tra nếu thực sự có nút được nhấn (tránh nhiễu xung)
    if (button_state != 0)
    {
        // Tùy thuộc vào giá trị nút bấm, bạn có thể cộng các giá trị khác nhau
        // Ở đây để đơn giản, mỗi lần nhấn bất kỳ nút nào sẽ tăng counter lên 1
        counter++;

        // Khống chế bộ đếm trong phạm vi 8-bit (0-255) tương ứng 8 đèn LED
        if (counter > 255)
        {
            counter = 0;
        }

        // Xuất giá trị nhị phân của bộ đếm ra 8 đèn LED
        XGpio_DiscreteWrite(&Gpio_Leds, LED_CHANNEL, counter);

        // In kết quả ra Terminal để xem (Rất hữu ích khi chạy QEMU giả lập)
        xil_printf("Nut bam duoc kich hoat! Trang thai nut: 0x%X | Gia tri Bo dem: %d\r\n", button_state, counter);
    }

    // QUAN TRỌNG: Xóa cờ ngắt trên khối GPIO để chuẩn bị cho lần nhấn tiếp theo
    XGpio_InterruptClear(GpioPtr, BUTTON_CHANNEL);
}