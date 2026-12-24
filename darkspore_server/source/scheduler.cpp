
// Include
#include "scheduler.h"

#include <utility>

// Scheduler
Scheduler::Scheduler() {
	mThread = std::thread([this] {
		std::unique_lock<std::mutex> eventLockUnique(mLock, std::defer_lock);
		while (mState.load(std::memory_order_relaxed) == 0) {
			eventLockUnique.lock();
			// Asked again under the lock: Shutdown may have come in between, and its signal is not repeated.
			if (mState.load(std::memory_order_relaxed) != 0) {
				return;
			}
			if (mTasks.empty()) {
				mSignal.wait(eventLockUnique);
				eventLockUnique.unlock();
				continue;
			}
			if (mSignal.wait_until(eventLockUnique, mTasks.top()->GetExecutionPoint()) != std::cv_status::timeout) {
				eventLockUnique.unlock();
				continue;
			}
			if (mTasks.empty()) {
				return; // Shutdown took them
			}

			auto task = mTasks.top();
			mTasks.pop();

			auto it = mTaskIds.find(task->GetId());
			if (it == mTaskIds.end()) {
				eventLockUnique.unlock();
				delete task;
				continue;
			}

			mTaskIds.erase(it);
			eventLockUnique.unlock();

			(*task)();
			delete task;
		}
	});
}

uint32_t Scheduler::AddTask(uint32_t delay, std::function<void(uint32_t)> f) {
	bool notify = false;
	mLock.lock();
	if (mState.load(std::memory_order_relaxed) != 0) {
		mLock.unlock();
		return 0;
	}

	if (++mLastTaskId == 0) {
		mLastTaskId = 1;
	}

	// Kept apart: once the lock is open, the task may have run already and be gone.
	const uint32_t id = mLastTaskId;
	auto task = new Task(delay, std::move(f));
	task->SetId(id);

	mTaskIds.insert(id);
	mTasks.push(task);

	notify = task == mTasks.top();
	mLock.unlock();
	if (notify) {
		mSignal.notify_one();
	}

	return id;
}

void Scheduler::CancelTask(uint32_t id) {
	if (id == 0) {
		return;
	}

	std::lock_guard<std::mutex> lockGuard(mLock);
	if (auto it = mTaskIds.find(id); it != mTaskIds.end()) {
		mTaskIds.erase(it);
	}
}

void Scheduler::Shutdown() {
	mLock.lock();
	mState.store(1, std::memory_order_relaxed);

	while (!mTasks.empty()) {
		delete mTasks.top();
		mTasks.pop();
	}

	mTaskIds.clear();
	mLock.unlock();
	mSignal.notify_one();

	if (mThread.joinable()) {
		mThread.join();
	}
}
