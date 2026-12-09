/*
 * Checklist 21: USB (basic connection + device recognized by the host)
 *
 * USB0 (EHCI0 + on-chip HS PHY, EVK connector USB_OTG0) runs as a USB HID mouse device (SDK USB
 * device stack + HID class, descriptors in tests/usb/ from the SDK usb_device_hid_mouse example).
 * The test passes when a host PC enumerates the device: bus reset, descriptors read and
 * SET_CONFIGURATION received within 15 s. The negotiated speed (HS/FS) is printed.
 * No mouse reports are sent, so the PC cursor does not move.
 *
 * The stack is started on the first run and stays attached; a later run detaches/re-attaches
 * (USB_DeviceStop/Run), so the host enumerates it again.
 */

#include <stdbool.h>

#include "FreeRTOS.h"
#include "task.h"

#include "fsl_debug_console.h"
#include "fsl_clock.h"
#include "fsl_power.h"
#include "fsl_reset.h"
#include "board.h"
#include "test_shell.h"

#include "usb_device_config.h"
#include "usb.h"
#include "usb_device.h"
#include "usb_device_class.h"
#include "usb_device_hid.h"
#include "usb_device_ch9.h"
#include "usb_device_descriptor.h"
#include "usb_phy.h"

#define USB_CONTROLLER     kUSB_ControllerEhci0
#define USB_IRQ_PRIORITY   (6U) /* below configMAX_SYSCALL_INTERRUPT_PRIORITY (numerically higher) */
#define USB_ENUM_WAIT_MS   (15000U)

typedef struct
{
    usb_device_handle device;
    class_handle_t hid;
    bool started;
    volatile uint8_t speed;
    volatile uint8_t configuration;
    volatile uint32_t bus_resets;
    volatile uint32_t descriptor_reads;
} usb_test_state_t;

static usb_test_state_t s_usb;

extern usb_device_class_struct_t g_UsbDeviceHidMouseConfig;

static usb_status_t usb_hid_callback(class_handle_t handle, uint32_t event, void *param);
static usb_status_t usb_device_callback(usb_device_handle handle, uint32_t event, void *param);

static usb_device_class_config_struct_t s_hid_config[1] = {{usb_hid_callback, (class_handle_t)NULL,
                                                            &g_UsbDeviceHidMouseConfig}};
static usb_device_class_config_list_struct_t s_config_list = {s_hid_config, usb_device_callback, 1U};

void USB0_IRQHandler(void)
{
    USB_DeviceEhciIsrFunction(s_usb.device);
    SDK_ISR_EXIT_BARRIER;
}

static usb_status_t usb_hid_callback(class_handle_t handle, uint32_t event, void *param)
{
    switch (event)
    {
        case kUSB_DeviceHidEventGetIdle:
        case kUSB_DeviceHidEventGetProtocol:
        case kUSB_DeviceHidEventSetIdle:
        case kUSB_DeviceHidEventSetProtocol:
        case kUSB_DeviceHidEventSendResponse:
            return kStatus_USB_Success;
        default:
            return kStatus_USB_InvalidRequest;
    }
}

static usb_status_t usb_device_callback(usb_device_handle handle, uint32_t event, void *param)
{
    usb_status_t error = kStatus_USB_InvalidRequest;
    uint8_t *p8        = (uint8_t *)param;
    uint16_t *p16      = (uint16_t *)param;

    switch (event)
    {
        case kUSB_DeviceEventBusReset:
            s_usb.bus_resets++;
            s_usb.configuration = 0U;
            if (USB_DeviceClassGetSpeed(USB_CONTROLLER, (uint8_t *)&s_usb.speed) == kStatus_USB_Success)
            {
                USB_DeviceSetSpeed(handle, s_usb.speed);
            }
            error = kStatus_USB_Success;
            break;
        case kUSB_DeviceEventSetConfiguration:
            if ((*p8 == 0U) || (*p8 == USB_HID_MOUSE_CONFIGURE_INDEX))
            {
                s_usb.configuration = *p8;
                error               = kStatus_USB_Success;
            }
            break;
        case kUSB_DeviceEventSetInterface:
            error = ((*p16 & 0xFFU) == 0U) ? kStatus_USB_Success : kStatus_USB_InvalidRequest;
            break;
        case kUSB_DeviceEventGetConfiguration:
            *p8   = s_usb.configuration;
            error = kStatus_USB_Success;
            break;
        case kUSB_DeviceEventGetInterface:
            *p16  = (*p16 & 0xFF00U); /* alternate setting 0 */
            error = kStatus_USB_Success;
            break;
        case kUSB_DeviceEventGetDeviceDescriptor:
            s_usb.descriptor_reads++;
            error = USB_DeviceGetDeviceDescriptor(handle, (usb_device_get_device_descriptor_struct_t *)param);
            break;
        case kUSB_DeviceEventGetConfigurationDescriptor:
            s_usb.descriptor_reads++;
            error = USB_DeviceGetConfigurationDescriptor(handle,
                                                         (usb_device_get_configuration_descriptor_struct_t *)param);
            break;
        case kUSB_DeviceEventGetStringDescriptor:
            s_usb.descriptor_reads++;
            error = USB_DeviceGetStringDescriptor(handle, (usb_device_get_string_descriptor_struct_t *)param);
            break;
        case kUSB_DeviceEventGetHidDescriptor:
            error = USB_DeviceGetHidDescriptor(handle, (usb_device_get_hid_descriptor_struct_t *)param);
            break;
        case kUSB_DeviceEventGetHidReportDescriptor:
            s_usb.descriptor_reads++;
            error = USB_DeviceGetHidReportDescriptor(handle, (usb_device_get_hid_report_descriptor_struct_t *)param);
            break;
        case kUSB_DeviceEventGetHidPhysicalDescriptor:
            error = USB_DeviceGetHidPhysicalDescriptor(handle, (usb_device_get_hid_physical_descriptor_struct_t *)param);
            break;
        default:
            break;
    }
    return error;
}

/* USB0 clocks, RAM and PHY (SDK usb_device_hid_mouse board hardware_init, EHCI0 part) */
static void usb_clock_init(void)
{
    const uint32_t usb_clock_hz = 24000000U;
    usb_phy_config_struct_t phy = {BOARD_USB_PHY_D_CAL, BOARD_USB_PHY_TXCAL45DP, BOARD_USB_PHY_TXCAL45DM};

    POWER_DisablePD(kPDRUNCFG_DSR_VDDN_COM);
    POWER_DisablePD(kPDRUNCFG_APD_USB0_SRAM);
    POWER_DisablePD(kPDRUNCFG_PPD_USB0_SRAM);
    POWER_ApplyPD();

    SYSCON4->USBPHY0_CLK_ACTIVE |= SYSCON4_USBPHY0_CLK_ACTIVE_IPG_CLK_ACTIVE_MASK;
    CLOCK_AttachClk(k32KHZ_WAKE_to_USB);
    CLOCK_AttachClk(kOSC_CLK_to_USB_24MHZ);
    CLOCK_EnableClock(kCLOCK_Usb0);
    CLOCK_EnableClock(kCLOCK_UsbphyRef);
    RESET_PeripheralReset(kUSB0_RST_SHIFT_RSTn);
    RESET_PeripheralReset(kUSBPHY0_RST_SHIFT_RSTn);
    CLOCK_EnableUsbhs0PhyPllClock(kCLOCK_Usbphy480M, usb_clock_hz);
    CLOCK_EnableUsbhs0Clock(kCLOCK_Usb480M, usb_clock_hz);
    USB_EhciPhyInit(USB_CONTROLLER, BOARD_XTAL_SYS_CLK_HZ, &phy);
}

static bool usb_start(void)
{
    usb_clock_init();
    if (USB_DeviceClassInit(USB_CONTROLLER, &s_config_list, &s_usb.device) != kStatus_USB_Success)
    {
        return false;
    }
    s_usb.hid = s_config_list.config->classHandle;

    NVIC_SetPriority(USB0_IRQn, USB_IRQ_PRIORITY);
    EnableIRQ(USB0_IRQn);
    s_usb.started = true;
    return true;
}

test_result_t test_usb(void)
{
    TickType_t t0;
    uint32_t ms;

    s_usb.bus_resets       = 0U;
    s_usb.descriptor_reads = 0U;
    s_usb.configuration    = 0U;
    s_usb.speed            = USB_SPEED_FULL;

    if (!s_usb.started)
    {
        if (!usb_start())
        {
            PRINTF("USB0 init       : FAIL (USB_DeviceClassInit)\r\n");
            return TEST_FAIL;
        }
        PRINTF("USB0 init       : HID mouse device, EHCI0 + HS PHY\r\n");
    }
    else
    {
        /* Detach (D+ pull-up off) long enough for the host to see it, then attach again */
        USB_DeviceStop(s_usb.device);
        vTaskDelay(pdMS_TO_TICKS(300));
        PRINTF("USB0 re-attach  : detached 300 ms\r\n");
    }
    USB_DeviceRun(s_usb.device);

    PRINTF(">>> connect EVK USB0 (USB_OTG0) to a PC within %u s\r\n", USB_ENUM_WAIT_MS / 1000U);
    t0 = xTaskGetTickCount();
    while ((s_usb.configuration == 0U) && ((xTaskGetTickCount() - t0) < pdMS_TO_TICKS(USB_ENUM_WAIT_MS)))
    {
        vTaskDelay(pdMS_TO_TICKS(10));
    }
    ms = (uint32_t)(xTaskGetTickCount() - t0) * portTICK_PERIOD_MS;

    PRINTF("Bus reset       : %u\r\n", s_usb.bus_resets);
    PRINTF("Descriptor reads: %u\r\n", s_usb.descriptor_reads);
    if (s_usb.configuration == 0U)
    {
        PRINTF("Enumeration     : not configured within %u s%s\r\n", USB_ENUM_WAIT_MS / 1000U,
               (s_usb.bus_resets == 0U) ? " (no bus reset: cable / host?)" : "");
        return TEST_FAIL;
    }
    PRINTF("Enumeration     : configured after %u ms, %s speed\r\n", ms,
           (s_usb.speed == USB_SPEED_HIGH) ? "high (480 Mbit/s)" : "full (12 Mbit/s)");
    PRINTF("Host            : should list a \"HID-compliant mouse\" (VID 0x%x PID 0x%x)\r\n", USB_DEVICE_VID,
           USB_DEVICE_PID);
    return TEST_PASS;
}
