#include "ByteArray.h"
#include "mtpz/TrustedApp.h"
#include "ptp/PipePacketer.h"
#include "ptp/Session.h"
#include <cstddef>
#include <cstdint>
#include <ptp/Device.h>

#include "enum.hpp"

// Export the C ABI from the shared library. On Windows the symbols are only
// visible to P/Invoke if they are explicitly exported; elsewhere we rely on
// default visibility (the lib is built with -fvisibility=default here anyway).
#if defined(_WIN32)
#  define ZDN_API __declspec(dllexport)
#else
#  define ZDN_API
#endif

struct ZuneDevice {
    using Ptr = ZuneDevice*;

    ZuneDevice(const mtp::ByteArray& identification, mtp::DevicePtr& device, mtp::SessionPtr& session, mtp::TrustedAppPtr& ta);
    ZuneDevice(const mtp::ByteArray& identification, mtp::DevicePtr& device, mtp::SessionPtr& session);
    ~ZuneDevice();

    mtp::ByteArray identification;
    mtp::DevicePtr device;
    mtp::SessionPtr session;
    mtp::TrustedAppPtr ta;
};

extern "C" {
ZDN_API auto OpenConnection(ZuneDevice::Ptr* out_device_ptr) -> Result;
ZDN_API auto CloseConnection(ZuneDevice::Ptr device) -> void;

ZDN_API auto GetDeviceFamily(ZuneDevice::Ptr device) -> uint8_t;

ZDN_API auto PollData(ZuneDevice::Ptr device, std::uint8_t* out_buffer, std::size_t size, std::size_t* out_bytesRead) -> Result;
ZDN_API auto SendData(ZuneDevice::Ptr device, std::uint8_t* buffer, std::size_t size) -> Result;
}
