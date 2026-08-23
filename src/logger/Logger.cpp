#include "Logger.hpp"
#include "lib.hpp"
#include "lib/nx/kernel/svc.h"
#include "nifm.h"
#include "socket.h"
#include "util.h"

#define ISEMU false

char socketPool[0x600000 + 0x20000] __attribute__((aligned(0x1000)));

Logger& Logger::instance() {
    static Logger instance;
    return instance;
}

nn::Result Logger::init(const char* ip, u16 port) {
    in_addr hostAddress = {0};
    sockaddr serverAddress = {0};

    if (mState != LoggerState::UNINITIALIZED)
        return -1;

    mIsEmulator = ISEMU;

    if (mIsEmulator) {
        mState = LoggerState::CONNECTED;
        return 0;
    }

    nn::nifm::Initialize();

    nn::socket::Initialize(socketPool, 0x600000, 0x20000, 0xE);

    nn::nifm::SubmitNetworkRequest();

    while (nn::nifm::IsNetworkRequestOnHold()) {
    }

    if (!nn::nifm::IsNetworkAvailable()) {
        mState = LoggerState::UNAVAILABLE;
        return -1;
    }

    if ((mSocketFd = nn::socket::Socket(2, 1, 0)) < 0) {
        mState = LoggerState::UNAVAILABLE;
        return -1;
    }

    nn::socket::InetAton(ip, &hostAddress);

    serverAddress.address = hostAddress;
    serverAddress.port = nn::socket::InetHtons(port);
    serverAddress.family = 2;

    nn::Result result = nn::socket::Connect(mSocketFd, &serverAddress, sizeof(serverAddress));

    mState = result.isSuccess() ? LoggerState::CONNECTED : LoggerState::DISCONNECTED;

    if (mState == LoggerState::CONNECTED) {
        Logger::log("Connected!\n");
    }

    return result;
}

void Logger::log(const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);

    char buffer[0x500] = {};

    // Format the variadic arguments into the buffer
    int length = nn::util::VSNPrintf(buffer, sizeof(buffer), fmt, args);

    va_end(args);

    if (length > 0) {
        // Send the formatted string to the debug output
        svcOutputDebugString(buffer, static_cast<size_t>(length));
    }
}

void Logger::log(const char* fmt, va_list args) {
    char buffer[0x500] = {};

    // Format the variadic arguments into the buffer
    int length = nn::util::VSNPrintf(buffer, sizeof(buffer), fmt, args);

    va_end(args);

    if (length > 0) {
        // Send the formatted string to the debug output
        svcOutputDebugString(buffer, static_cast<size_t>(length));
    }
}
