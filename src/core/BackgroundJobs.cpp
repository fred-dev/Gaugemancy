#include "BackgroundJobs.h"

#include <algorithm>

namespace gm {

BackgroundJobs::BackgroundJobs() : thread_([this] { run(); }) {}

BackgroundJobs::~BackgroundJobs() {
	{
		std::lock_guard<std::mutex> lock(mutex_);
		stopping_ = true;
	}
	wake_.notify_all();
	if (thread_.joinable()) thread_.join();
}

void BackgroundJobs::post(const std::string & name, Job job, const std::string & replaceKey) {
	{
		std::lock_guard<std::mutex> lock(mutex_);
		if (!replaceKey.empty()) {
			queue_.erase(std::remove_if(queue_.begin(), queue_.end(),
							 [&](const Entry & e) { return e.key == replaceKey; }),
				queue_.end());
		}
		queue_.push_back({ name, replaceKey, std::move(job) });
	}
	wake_.notify_one();
}

std::vector<BackgroundJobs::Result> BackgroundJobs::takeResults() {
	std::lock_guard<std::mutex> lock(mutex_);
	std::vector<Result> out;
	out.swap(results_);
	return out;
}

void BackgroundJobs::waitIdle() {
	std::unique_lock<std::mutex> lock(mutex_);
	idle_.wait(lock, [this] { return queue_.empty() && !busy_; });
}

void BackgroundJobs::run() {
	std::unique_lock<std::mutex> lock(mutex_);
	for (;;) {
		wake_.wait(lock, [this] { return stopping_ || !queue_.empty(); });
		if (queue_.empty()) {
			if (stopping_) return; // only after every posted job has run
			continue;
		}
		Entry entry = std::move(queue_.front());
		queue_.pop_front();
		busy_ = true;
		lock.unlock();
		std::string error = entry.job ? entry.job() : std::string();
		lock.lock();
		busy_ = false;
		results_.push_back({ entry.name, error });
		if (queue_.empty()) idle_.notify_all();
	}
}

} // namespace gm
