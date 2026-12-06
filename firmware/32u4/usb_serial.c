/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "usb_serial.h"
#include "Descriptors.h"
#include <util/atomic.h>

static USB_ClassInfo_CDC_Device_t cdc = {
    .Config = {
        .ControlInterfaceNumber = INTERFACE_ID_CDC_CCI,
        .DataINEndpoint = { .Address = CDC_TX_EPADDR, .Size = CDC_TXRX_EPSIZE, .Banks = 1 },
        .DataOUTEndpoint = { .Address = CDC_RX_EPADDR, .Size = CDC_TXRX_EPSIZE, .Banks = 1 },
        .NotificationEndpoint = {
            .Address = CDC_NOTIFICATION_EPADDR, .Size = CDC_NOTIFICATION_EPSIZE, .Banks = 1
        }
    }
};

static volatile uint8_t session;
static volatile bool endpoints_ready;
static volatile bool dtr_seen, dtr_asserted;

void usb_serial_init(void)
{
    USB_Init();
}

void usb_serial_task(void)
{
    USB_USBTask();
    /* Data endpoints are explicitly packetized below. Do not call the CDC
     * autoflush/stream functions: those can wait on an unresponsive host. */
}

bool usb_serial_connected(void)
{
    return endpoints_ready && USB_DeviceState == DEVICE_STATE_Configured &&
        (!dtr_seen || dtr_asserted);
}

uint8_t usb_serial_session(void)
{
    return session;
}

int16_t usb_serial_read(void)
{
    int16_t value = -1;
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
        if (usb_serial_connected()) {
            Endpoint_SelectEndpoint(CDC_RX_EPADDR);
            if (Endpoint_IsOUTReceived()) {
                if (Endpoint_BytesInEndpoint()) value = Endpoint_Read_8();
                if (!Endpoint_BytesInEndpoint()) Endpoint_ClearOUT();
            }
        }
    }
    return value;
}

bool usb_serial_send(const uint8_t *data, uint8_t length)
{
    if (length > CDC_TXRX_EPSIZE)
        return false;
    bool sent = false;
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
        if (usb_serial_connected()) {
            Endpoint_SelectEndpoint(CDC_TX_EPADDR);
            if (Endpoint_IsINReady()) {
                for (uint8_t i = 0; i < length; ++i) Endpoint_Write_8(data[i]);
                Endpoint_ClearIN();
                sent = true;
            }
        }
    }
    return sent;
}

void usb_serial_detach(void)
{
    USB_Disable();
}

void EVENT_USB_Device_ConfigurationChanged(void)
{
    endpoints_ready = CDC_Device_ConfigureEndpoints(&cdc);
    dtr_seen = false;
    dtr_asserted = false;
    /* A COM port is usable without DTR, including Qt's default settings. */
    cdc.State.LineEncoding.BaudRateBPS = 115200;
    cdc.State.LineEncoding.DataBits = 8;
    ++session;
}

void EVENT_USB_Device_ControlRequest(void)
{
    CDC_Device_ProcessControlRequest(&cdc);
}

/* LUFA 170418 uses "ControLine" (without the second l) in this callback. */
void EVENT_CDC_Device_ControLineStateChanged(USB_ClassInfo_CDC_Device_t *const interface)
{
    bool dtr = (interface->State.ControlLineStates.HostToDevice & CDC_CONTROL_LINE_OUT_DTR) != 0;
    if (dtr) dtr_seen = true;
    if (dtr != dtr_asserted) {
        dtr_asserted = dtr;
        Endpoint_ResetEndpoint(CDC_RX_EPADDR);
        Endpoint_ResetEndpoint(CDC_TX_EPADDR);
        ++session;
    }
}

void EVENT_USB_Device_Reset(void)
{
    endpoints_ready = false;
    ++session;
}

void EVENT_USB_Device_Disconnect(void)
{
    endpoints_ready = false;
    ++session;
}

void EVENT_USB_Device_Suspend(void)
{
    ++session;
}

void EVENT_USB_Device_WakeUp(void)
{
    ++session;
}
