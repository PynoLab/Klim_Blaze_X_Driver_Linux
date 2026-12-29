#pragma once

#include <libusb.h>

#include <array>
#include <cstdint>
#include <initializer_list>
#include <string>

class KlimBlazeX
{
public:
    using Packet = std::array<uint8_t, 17>;

    KlimBlazeX() = default;

    ~KlimBlazeX()
    {
        close();
        if (context_)
            libusb_exit(context_);
    }

    KlimBlazeX(const KlimBlazeX &) = delete;
    KlimBlazeX &operator=(const KlimBlazeX &) = delete;

    bool bind(uint16_t vendorId, uint16_t productId)
    {
        close();
        if (!context_)
        {
            lastError_ = libusb_init(&context_);
            if (lastError_ != LIBUSB_SUCCESS)
            {
                context_ = nullptr;
                return false;
            }
        }

        handle_ = libusb_open_device_with_vid_pid(context_, vendorId, productId);
        if (!handle_)
        {
            lastError_ = LIBUSB_ERROR_NO_DEVICE;
            return false;
        }

        libusb_set_auto_detach_kernel_driver(handle_, 1);
        lastError_ = LIBUSB_SUCCESS;
        return true;
    }

    bool isBind() const
    {
        if (!handle_)
            return false;
        const int status = libusb_kernel_driver_active(handle_, INTERFACE_NUM);
        return status >= 0 || status == LIBUSB_ERROR_NOT_SUPPORTED;
    }

    bool setNeon() { return send(makePacket(LIGHTING, {0x03, 0x00, 0xff, 0xf8, 0x96, 0x96})); }
    bool setStream() { return send(makePacket(LIGHTING, {0x00, 0x00, 0xff, 0xf8, 0x03, 0xfc})); }
    bool setColor(uint8_t r, uint8_t g, uint8_t b)
    {
        return send(makePacket(LIGHTING, {0x02, r, g, b, 0xff, 0xff}));
    }
    bool set20MinInactivity() { return send(makePacket(INACTIVITY, {0x78})); }

    int getLastErrorCode() const { return lastError_; }
    std::string getMessageError() const { return libusb_strerror(static_cast<libusb_error>(lastError_)); }

    static Packet makePacket(uint8_t address, std::initializer_list<uint8_t> data)
    {
        Packet packet{0x08, 0x07, 0x00, 0x00, address, static_cast<uint8_t>(data.size() + 1)};

        std::size_t i = 6;
        uint8_t sum = 0;
        for (uint8_t byte : data)
        {
            packet[i++] = byte;
            sum = static_cast<uint8_t>(sum + byte);
        }
        packet[i] = static_cast<uint8_t>(CHECKSUM - sum);

        sum = 0;
        for (uint8_t byte : packet)
            sum = static_cast<uint8_t>(sum + byte);
        packet.back() = static_cast<uint8_t>(CHECKSUM - sum);
        return packet;
    }

private:
    static constexpr int INTERFACE_NUM = 1;
    static constexpr uint8_t LIGHTING = 0xa0;
    static constexpr uint8_t INACTIVITY = 0xad;
    static constexpr uint8_t CHECKSUM = 0x55;
    static constexpr unsigned TIMEOUT_MS = 200;

    void close()
    {
        if (handle_)
            libusb_close(handle_);
        handle_ = nullptr;
    }

    bool send(Packet packet)
    {
        if (!handle_)
        {
            lastError_ = LIBUSB_ERROR_NO_DEVICE;
            return false;
        }

        lastError_ = libusb_claim_interface(handle_, INTERFACE_NUM);
        if (lastError_ != LIBUSB_SUCCESS)
            return false;

        const int sent = libusb_control_transfer(handle_, 0x21, 0x09, 0x0308, INTERFACE_NUM,
                                                 packet.data(), packet.size(), TIMEOUT_MS);
        const int released = libusb_release_interface(handle_, INTERFACE_NUM);

        if (sent < 0)
            lastError_ = sent;
        else if (sent != static_cast<int>(packet.size()))
            lastError_ = LIBUSB_ERROR_IO;
        else
            lastError_ = released;

        return lastError_ == LIBUSB_SUCCESS;
    }

    libusb_context *context_ = nullptr;
    libusb_device_handle *handle_ = nullptr;
    int lastError_ = LIBUSB_SUCCESS;
};