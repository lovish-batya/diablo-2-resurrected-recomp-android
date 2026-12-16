#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>

// Renderer-thread only. Each reason has an independent present-based cooldown:
// a persistent failure can be sampled again without an exhaustible quota.
class XbgFsrDiagnostics {
public:
    enum Reason : unsigned {
        ProducerAttachment, ProducerImage, ProducerViewImage, ProducerViewFormat,
        ProducerViewport, ProducerCoverage,
        ProducerPool, ProducerRecord, ProducerInvalidated,
        PreflightRequestChanged, PreflightNoProducer, PreflightFrame,
        PreflightGeneration, PreflightDisabled, PreflightCapture,
        PreflightProvenance, PreflightPendingUnsafe, PreflightPending,
        ConsumerDisabled, ConsumerCapture, ConsumerProvenance,
        ConsumerPendingWriteback, ConsumerPendingReport,
        ConsumerProducerExpired, ConsumerProducerIdentity, ConsumerImageIndex,
        ConsumerProducerChanged, ConsumerPool, ConsumerView, ConsumerFormat,
        ConsumerLevels, ConsumerLayers, ConsumerDepth, ConsumerSamples,
        ConsumerTargetType, ConsumerOutputMissing, ConsumerOutputView,
        ConsumerOutputRange, ConsumerOutputOverlap, ConsumerOutputShape,
        ConsumerOutputExtent, ConsumerViewport, ConsumerBinding, ConsumerSlot, ConsumerSlotBudget,
        ConsumerPipelineGuard, ConsumerPipelineCreate, ConsumerRecord,
        ConsumerNoBinding, ConsumerNotEncoded, ShadowMatch, ShadowOther,
        ShadowNoBinding, Count
    };
    enum Attachment : uint32_t {
        AttachmentCount=1, AttachmentMissing=2, AttachmentView=4, AttachmentMask=8
    };
    static constexpr uint64_t RepeatPresents=300;
    static_assert(Count<=64,"diagnostic reason count exceeds the rate bound");
    static uint32_t attachment_rejections(int n,bool color,bool view,uint32_t mask) {
        return (n!=1?AttachmentCount:0u) | (!color?AttachmentMissing:0u) |
               (view?AttachmentView:0u) | ((mask&15)!=15?AttachmentMask:0u);
    }
    // The FSR backend returns only these static strings. Unknown strings are
    // never copied to the log and share a bounded "other" bucket.
    static uint32_t failure_detail(const char *text,const char **safe_name) {
        static const char *const names[]={
            "invalid Vulkan device", "RGBA8 storage or sampling unsupported",
            "RGBA8 image usage unsupported", "sampler creation failed", "FSR pipeline creation failed",
            "invalid FSR input", "unsupported scale or sharpness", "FSR extent exceeds device limits",
            "FSR image allocation failed", "FSR descriptor pool failed", "FSR descriptor allocation failed",
            "unsupported FSR format", "FSR intermediate format unsupported", "FSR source sampling unsupported",
            "FSR intermediate image usage unsupported", "FSR device limits unsupported"
        };
        for(unsigned i=0;i<sizeof(names)/sizeof(names[0]);++i)
            if(text && !std::strcmp(text,names[i])){*safe_name=names[i];return 1u<<i;}
        *safe_name="other";return 1u<<31;
    }
private:
    uint64_t last_present_[Count]{};
    bool emitted_[Count]{};
public:
    // At most one observation per reason in any 300-present interval,
    // independent of settings changes or varying detail bits. If the present
    // counter restarts with a new renderer, resume sampling that reason.
    bool take(uint64_t present,Reason reason,uint32_t detail=1) {
        if(reason>=Count || !detail)return false;
        if(emitted_[reason] && present>=last_present_[reason] &&
           present-last_present_[reason]<RepeatPresents)return false;
        emitted_[reason]=true;
        last_present_[reason]=present;
        return true;
    }
};
