#pragma once

// -----------------------------------------------------------------------------
// BackgroundJobs: runs short jobs (file writes) on one worker thread, in the
// order they were posted, so the control loop never waits for the USB stick.
//
//   jobs.post("save state", [=] { std::string e; return store.saveState(p, s, e) ? "" : e; });
//   for (auto & r : jobs.takeResults()) log(r);   // on the control thread
//
// A job returns "" on success or an error message. Results are collected for
// the control thread (takeResults()). The destructor finishes every job that
// was already posted, so nothing is lost when the app quits.
// -----------------------------------------------------------------------------

#include <condition_variable>
#include <deque>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace gm {

class BackgroundJobs {
public:
	using Job = std::function<std::string()>;

	struct Result {
		std::string name;
		std::string error; ///< "" = done
	};

	BackgroundJobs();
	~BackgroundJobs();
	BackgroundJobs(const BackgroundJobs &) = delete;
	BackgroundJobs & operator=(const BackgroundJobs &) = delete;

	/// Queue a job. `replaceKey`, when not empty, drops a queued (not yet
	/// started) job with the same key first, so only the latest of a burst of
	/// identical saves runs.
	void post(const std::string & name, Job job, const std::string & replaceKey = "");

	/// Results of the jobs finished since the last call.
	std::vector<Result> takeResults();

	/// Block until every posted job has run (tests, shutdown).
	void waitIdle();

private:
	struct Entry {
		std::string name;
		std::string key;
		Job job;
	};

	void run();

	std::mutex mutex_;
	std::condition_variable wake_;
	std::condition_variable idle_;
	std::deque<Entry> queue_;
	std::vector<Result> results_;
	bool busy_ = false;
	bool stopping_ = false;
	std::thread thread_;
};

} // namespace gm
