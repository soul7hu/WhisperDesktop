#pragma once
#include "ManagementLayer.h"
#include <vector>
namespace WhisperDesktop {
enum class QueueItemState : std::uint8_t { Pending, Running, Completed, Stopped, Failed, Cancelled };
inline bool isQueueTerminal(QueueItemState s) noexcept { return s==QueueItemState::Completed||s==QueueItemState::Stopped||s==QueueItemState::Failed||s==QueueItemState::Cancelled; }
struct QueueJobSpec {
 std::wstring inputPath, outputPath, outputPathKey, vadModelPath;
 // Per-job backend settings are captured with the request; queue dispatch must not
 // inherit mutable global backend options from whichever job was added last.
 std::uint32_t language=0, outputFormat=0, vulkanThreads=0, cudaThreads=0;
 std::int32_t vulkanDevice=-1, cudaDevice=-1;
 EngineChoice engineChoice=EngineChoice::BuiltinWhisper;
 bool translate=false, useVad=false, replaceOutput=false, verifyAudio=true;
};
struct QueueItem { std::uint64_t id=0; QueueJobSpec request; QueueItemState state=QueueItemState::Pending; double progress=0.0; std::uint32_t stage=0; std::wstring status; };
class SequentialJobQueue {
 mutable std::mutex mutex_; std::vector<QueueItem> items_; std::uint64_t nextId_=1, activeId_=0; bool started_=false;
 bool hasPendingLocked() const noexcept { for(const auto& x:items_) if(x.state==QueueItemState::Pending) return true; return false; }
public:
 SequentialJobQueue()=default; SequentialJobQueue(const SequentialJobQueue&)=delete; SequentialJobQueue& operator=(const SequentialJobQueue&)=delete;
 bool enqueue(const QueueJobSpec& r,std::uint64_t& id) {
  id=0; if(r.inputPath.empty()||r.language==UINT32_MAX||!isWhisperEngineChoiceValue(static_cast<std::uint32_t>(r.engineChoice))||(r.useVad&&r.vadModelPath.empty())||r.vulkanThreads>256u||r.vulkanDevice < -1||r.vulkanDevice>127||r.cudaThreads>256u||r.cudaDevice < -1||r.cudaDevice>127||(r.outputFormat!=0&&(r.outputPath.empty()||r.outputPathKey.empty()))) return false;
  std::lock_guard<std::mutex> lock(mutex_); if(nextId_==0) return false;
  if(r.outputFormat!=0) for(const auto& x:items_) if((x.state==QueueItemState::Pending||x.state==QueueItemState::Running)&&x.request.outputFormat!=0&&x.request.outputPathKey==r.outputPathKey) return false;
  QueueItem x; x.id=nextId_++; x.request=r; items_.push_back(std::move(x)); id=items_.back().id; return true;
 }
 bool start(){std::lock_guard<std::mutex> lock(mutex_); if(activeId_!=0||!hasPendingLocked()) return false; started_=true; return true;}
 bool beginNext(QueueItem& active){std::lock_guard<std::mutex> lock(mutex_); if(!started_||activeId_!=0)return false; for(auto& x:items_)if(x.state==QueueItemState::Pending){x.state=QueueItemState::Running;x.progress=0;x.status=L"Starting";activeId_=x.id;active=x;return true;}started_=false;return false;}
 bool updateProgress(std::uint64_t id,double f,std::uint32_t stage,const std::wstring& status){std::lock_guard<std::mutex> lock(mutex_);if(id==0||id!=activeId_)return false;for(auto& x:items_)if(x.id==id&&x.state==QueueItemState::Running){x.progress=!(f>=0.0)?0.0:(f>1.0?1.0:f);x.stage=stage;x.status=status;return true;}return false;}
 bool finish(std::uint64_t id,QueueItemState terminal,const std::wstring& status={}){if(terminal!=QueueItemState::Completed&&terminal!=QueueItemState::Stopped&&terminal!=QueueItemState::Failed)return false;std::lock_guard<std::mutex> lock(mutex_);if(id==0||id!=activeId_)return false;for(auto& x:items_)if(x.id==id&&x.state==QueueItemState::Running){x.state=terminal;if(terminal==QueueItemState::Completed)x.progress=1.0;x.status=status;activeId_=0;if(!hasPendingLocked())started_=false;return true;}return false;}
 bool cancelPending(std::uint64_t id){std::lock_guard<std::mutex> lock(mutex_);if(id==0||id==activeId_)return false;for(auto& x:items_)if(x.id==id&&x.state==QueueItemState::Pending){x.state=QueueItemState::Cancelled;x.status=L"Cancelled before starting";if(!hasPendingLocked()&&activeId_==0)started_=false;return true;}return false;}
 bool retry(std::uint64_t id){std::lock_guard<std::mutex> lock(mutex_);if(id==0||id==activeId_)return false;for(auto& x:items_)if(x.id==id&&(x.state==QueueItemState::Failed||x.state==QueueItemState::Stopped||x.state==QueueItemState::Cancelled)){if(x.request.outputFormat!=0&&!x.request.outputPathKey.empty())for(const auto& y:items_)if(y.id!=id&&(y.state==QueueItemState::Pending||y.state==QueueItemState::Running)&&y.request.outputFormat!=0&&y.request.outputPathKey==x.request.outputPathKey)return false;x.state=QueueItemState::Pending;x.progress=0;x.status.clear();return true;}return false;}
 bool remove(std::uint64_t id){std::lock_guard<std::mutex> lock(mutex_);if(id==0||id==activeId_)return false;for(auto it=items_.begin();it!=items_.end();++it)if(it->id==id){if(it->state==QueueItemState::Running)return false;items_.erase(it);if(!hasPendingLocked()&&activeId_==0)started_=false;return true;}return false;}
 std::size_t cancelPending(){std::lock_guard<std::mutex> lock(mutex_);std::size_t n=0;for(auto& x:items_)if(x.state==QueueItemState::Pending){x.state=QueueItemState::Cancelled;x.status=L"Cancelled before starting";++n;}if(activeId_==0)started_=false;return n;}
 std::uint64_t activeId()const{std::lock_guard<std::mutex> lock(mutex_);return activeId_;}
 std::size_t pendingCount()const{std::lock_guard<std::mutex> lock(mutex_);std::size_t n=0;for(const auto& x:items_)if(x.state==QueueItemState::Pending)++n;return n;}
 std::vector<QueueItem> snapshot()const{std::lock_guard<std::mutex> lock(mutex_);return items_;}
};
}
