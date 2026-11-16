#include "pch.h"

#include "UnityVideoTrackSource.h"
#include "VideoFrameAdapter.h"
#include "VideoFrameScheduler.h"

namespace unity
{
namespace webrtc
{

    ::webrtc::scoped_refptr<UnityVideoTrackSource> UnityVideoTrackSource::Create(
        bool is_screencast, std::optional<bool> needs_denoising, TaskQueueFactory* taskQueueFactory)
    {
        return ::webrtc::make_ref_counted<UnityVideoTrackSource>(is_screencast, needs_denoising, taskQueueFactory);
    }

    UnityVideoTrackSource::UnityVideoTrackSource(
        bool is_screencast, std::optional<bool> needs_denoising, TaskQueueFactory* taskQueueFactory)
        : AdaptedVideoTrackSource(/*required_alignment=*/1)
        , is_screencast_(is_screencast)
        , syncApplicationFramerate_(true)
    {
        taskQueue_ =
            taskQueueFactory->CreateTaskQueue("VideoFrameScheduler", TaskQueueFactory::Priority::NORMAL);
        scheduler_ = std::make_unique<VideoFrameScheduler>(taskQueue_.get());
        scheduler_->Start(std::bind(&UnityVideoTrackSource::OnUpdateVideoFrame, this));
        if (syncApplicationFramerate_)
            scheduler_->Pause(true);
    }

    UnityVideoTrackSource::~UnityVideoTrackSource() { scheduler_ = nullptr; }

    UnityVideoTrackSource::FrameAdaptationParams
    UnityVideoTrackSource::ComputeAdaptationParams(int width, int height, int64_t time_us)
    {
        FrameAdaptationParams result { false, 0, 0, 0, 0, 0, 0 };
        result.should_drop_frame = !AdaptFrame(
            width,
            height,
            time_us,
            &result.scale_to_width,
            &result.scale_to_height,
            &result.crop_width,
            &result.crop_height,
            &result.crop_x,
            &result.crop_y);
        return result;
    }

    UnityVideoTrackSource::SourceState UnityVideoTrackSource::state() const { return kLive; }

    bool UnityVideoTrackSource::remote() const { return false; }

    bool UnityVideoTrackSource::is_screencast() const { return is_screencast_; }

    std::optional<bool> UnityVideoTrackSource::needs_denoising() const { return needs_denoising_; }

    void UnityVideoTrackSource::OnUpdateVideoFrame()
    {
        const std::unique_lock<std::mutex> lock(mutex_);
        CaptureVideoFrame();
    }

    void UnityVideoTrackSource::CaptureVideoFrame()
    {
        // The newest frame the GPU has finished; it and everything older leave the queue. None finished yet: send
        // nothing now, a later call will (never wait here: this can run on the render thread).
        auto ready = pending_.end();
        for (auto it = pending_.end(); it != pending_.begin();)
        {
            --it;
            const auto& candidate = *it;
            if (!candidate->HasGpuMemoryBuffer() || candidate->GetGpuMemoryBuffer()->IsReady())
            {
                ready = it;
                break;
            }
        }
        if (ready == pending_.end())
        {
            if (pending_.size() >= kMaxPendingFrames)
            {
                RTC_LOG(LS_WARNING) << "UnityVideoTrackSource: none of " << pending_.size()
                                    << " captured frames finished on the GPU yet; dropping the oldest";
            }
            return;
        }
        ::webrtc::scoped_refptr<VideoFrame> frame = *ready;
        pending_.erase(pending_.begin(), ready + 1);

        const int orig_width = frame->size().width();
        const int orig_height = frame->size().height();
        const int64_t now_us = ::webrtc::TimeMicros();
        FrameAdaptationParams frame_adaptation_params = ComputeAdaptationParams(orig_width, orig_height, now_us);
        if (frame_adaptation_params.should_drop_frame)
            return;

        const webrtc::TimeDelta timestamp = frame->timestamp();
        ::webrtc::scoped_refptr<VideoFrameAdapter> frame_adapter(
            new ::webrtc::RefCountedObject<VideoFrameAdapter>(std::move(frame)));

        ::webrtc::VideoFrame::Builder builder = ::webrtc::VideoFrame::Builder()
                                                    .set_video_frame_buffer(std::move(frame_adapter))
                                                    .set_timestamp_us(timestamp.us());
        OnFrame(builder.build());
    }

    void UnityVideoTrackSource::SendFeedback()
    {
        float maxFramerate = video_adapter()->GetMaxFramerate();
        if (maxFramerate == std::numeric_limits<float>::infinity())
            return;
        scheduler_->SetMaxFramerateFps(static_cast<int>(maxFramerate));
    }

    void UnityVideoTrackSource::OnFrameCaptured(::webrtc::scoped_refptr<VideoFrame> frame)
    {
        SendFeedback();

        const std::unique_lock<std::mutex> lock(mutex_);
        pending_.push_back(std::move(frame));
        // Each pending frame holds a pooled GPU buffer (the pool is shared by every track): keep only the newest few
        while (pending_.size() > kMaxPendingFrames)
            pending_.pop_front();

        if (syncApplicationFramerate_)
            CaptureVideoFrame();
    }

    void UnityVideoTrackSource::SetSyncApplicationFramerate(bool value)
    {
        if (syncApplicationFramerate_ == value)
            return;

        scheduler_->Pause(value);
        syncApplicationFramerate_ = value;
    }

} // end namespace webrtc
} // end namespace unity
