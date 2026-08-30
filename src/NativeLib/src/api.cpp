#include "api.hpp"
#include "ByteArray.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>

#include <mtp/log.h>
#include <mtpz/TrustedApp.h>
#include <ptp/Device.h>
#include <ptp/PipePacketer.h>
#include <usb/Context.h>
#include <usb/DeviceDescriptor.h>
#include <vector>
#include <filesystem>

namespace fs = std::filesystem;

static const char* GetHomeDir() {
    if (const char* home = std::getenv("HOME")) {
        return home;
    }
#ifdef _WIN32
    // Windows has no HOME; fall back to the user profile directory.
    if (const char* profile = std::getenv("USERPROFILE")) {
        return profile;
    }
#endif
    return nullptr;
}

// Known Zune USB ids (vendor is always Microsoft, 0x045e). Passing an explicit
// filter matters on Windows: with an empty filter mtp::Device::FindFirst() opens
// every USB device it can (libusb's HID fallback included), which both fails and,
// on the Windows backend, can crash inside unrelated composite HID devices.
static const char* const kZuneFilters[] = {
    "045e:0710", // Zune 1st gen (Zune 30 / Keel)
    "045e:0719", // Zune (MTP mode)
    "045e:0720", // Zune 2nd gen flash (4/8/16 / Scorpius)
    "045e:0730", // Zune 2nd gen HDD (80/120 / Draco)
    "045e:0640", // Zune HD (Pavo)
    "045e:063e", // Zune HD (alternate)
};

static mtp::DevicePtr FindZune() {
    auto ctx = std::make_shared<mtp::usb::Context>();
    for (const char* filter : kZuneFilters) {
        try {
            if (auto device = mtp::Device::FindFirst(ctx, filter)) {
                return device;
            }
        } catch (const std::exception& ex) {
            mtp::error("FindZune(", filter, "): ", ex.what());
        }
    }
    return nullptr;
}

std::string GetMtpzDataPath() {
    const char* home = GetHomeDir();
    fs::path mtpz(".mtpz-data");

    if(home == nullptr) {
        return mtpz.string();
    }

    fs::path home_variant = fs::path(home) / mtpz;
    if(fs::exists(home_variant)) {
        return home_variant.string();
    }

    return mtpz.string();
}

ZuneDevice::ZuneDevice(const mtp::ByteArray& identification, mtp::DevicePtr& device, mtp::SessionPtr& session, mtp::TrustedAppPtr& ta)
    : device(device), session(session), ta(ta), identification(identification) {}

ZuneDevice::ZuneDevice(const mtp::ByteArray& identification, mtp::DevicePtr& device, mtp::SessionPtr& session)
    : device(device), session(session), ta(nullptr), identification(identification) {}

ZuneDevice::~ZuneDevice() {}

auto OpenConnection(ZuneDevice::Ptr* out_devicePtr) -> Result {
    *out_devicePtr = 0;

    try {
        auto device = FindZune();
        if (!device) {
            return Result::ErrorNoDevice;
        }

        auto session = device->OpenSession(1);
        auto devinfo = session->GetDeviceInfo();

        mtp::ByteArray identificaiton = session->GetDeviceProperty(mtp::DeviceProperty(0xD21A));

        // Expected to fail when the session has not been authenticated yet
        bool sessionAuthenticated = true;
        try {
            session->XnaOpenSession();
        } catch (...) {
            sessionAuthenticated = false;
        }

        if (!sessionAuthenticated) {
            auto ta = mtp::TrustedApp::Create(session, GetMtpzDataPath());

            if (!ta) {
                return Result::ErrorHandshakeFailed;
            }

            ta->Authenticate(true);

            *out_devicePtr = new ZuneDevice(identificaiton, device, session, ta);
        } else {
            *out_devicePtr = new ZuneDevice(identificaiton, device, session);
        }
    } catch (...) {
        return Result::ErrorConnectionFailed;
    }

    return Result::Ok;
}

auto CloseConnection(ZuneDevice::Ptr device) -> void {
    try {
        device->session->XnaCloseSession();
        delete device;
    } catch (...) { }
}

auto PollData(ZuneDevice::Ptr device, std::uint8_t* out_buffer, std::size_t size, std::size_t* out_bytesRead)
    -> Result {
    try {
        auto result = device->session->XnaPollData();
        *out_bytesRead = result.size();

        if (result.empty()) {
            return Result::Ok;
        }

        if (size < result.size()) {
            return Result::ErrorBufferTooSmall;
        }
        std::memcpy(out_buffer, result.data(), std::min(size, result.size()));
    } catch (...) {
        return Result::ErrorReadFailed;
    }

    return Result::Ok;
}

auto SendData(ZuneDevice::Ptr device, std::uint8_t* buffer, std::size_t size) -> Result {
    try {
        std::vector<std::uint8_t> data(buffer, buffer + size);
        auto response = device->session->XnaSendData(data);
    } catch (...) {
        return Result::ErrorSendFailed;
    }

    return Result::Ok;
}

auto GetDeviceFamily(ZuneDevice::Ptr device) -> uint8_t {
    return device->identification[3];
}
