#include "pch.h"

#include "UnityLogStream.h"

namespace unity
{
namespace webrtc
{

    std::unique_ptr<UnityLogStream> UnityLogStream::log_stream;

    void UnityLogStream::OnLogMessage(const std::string& message)
    {
        logMessage(message, ::webrtc::LoggingSeverity::LS_INFO);
    }

    void UnityLogStream::OnLogMessage(const std::string& message, ::webrtc::LoggingSeverity severity)
    {
        logMessage(message, severity);
    }

    void UnityLogStream::AddLogStream(DelegateDebugLog callback, ::webrtc::LoggingSeverity loggingSeverity)
    {
        ::webrtc::LogMessage::LogTimestamps(true);
        // Unregister the previous sink before freeing it. Replacing it while it is still in
        // LogMessage's sink list left a dangling pointer there, and the next native log line
        // (e.g. from ~WebRtcVoiceEngine on Editor quit) used freed memory. Happens when
        // logging is configured twice without a domain reload in between.
        RemoveLogStream();
        log_stream.reset(new UnityLogStream(callback));
        ::webrtc::LogMessage::AddLogToStream(log_stream.get(), loggingSeverity);
    }

    void UnityLogStream::RemoveLogStream()
    {
        if (log_stream)
        {
            ::webrtc::LogMessage::RemoveLogToStream(log_stream.get());
            log_stream.reset();
        }
    }

    void UnityLogStream::logMessage(const std::string& message, ::webrtc::LoggingSeverity severity)
    {
        if (on_log_message != nullptr)
        {
            on_log_message(message.c_str(), severity);
        }
    }

}
}
