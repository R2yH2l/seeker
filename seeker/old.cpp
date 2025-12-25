//#include <filesystem>
//#include <iostream>
//#include <string>
//#include <vector>
//#include <deque>
//#include <mutex>
//#include <thread>
//#include <atomic>
//#include <cstdint>
//#include <condition_variable>
//#include <functional>
//#include <system_error>
//
//// Dispatcher used to wake main when any worker produces new directories
////static std::mutex dispatcher_mutex;
////static std::condition_variable dispatcher_cv;

//struct seeker_info {
//	std::filesystem::path target_path;
//	std::vector<std::filesystem::path> discovered_directories;
//	std::vector<std::filesystem::path> discovered_files;
//	std::size_t read_ind{ 0 };
//
//	std::mutex data_mutex;                 // protects this seeker's state
//	std::condition_variable notify_cv;
//	bool finished{ false };
//	bool busy{ false };
//
//	std::mutex* dispatcher_mutex;
//	std::condition_variable* dispatcher_cv;
//
//	seeker_info() = default;
//	seeker_info(const std::filesystem::path& p, std::mutex* m, std::condition_variable* cv) : target_path(p), dispatcher_mutex(m), dispatcher_cv(cv) {}
//	seeker_info(std::mutex* m, std::condition_variable* cv) : dispatcher_mutex(m), dispatcher_cv(cv) {}
//
//};
//
//void seek(seeker_info& info) {
//	std::unique_lock<std::mutex> lock(info.data_mutex);
//
//	std::filesystem::path target{};
//
//	while (true) {
//		// Wait for a target to be assigned
//		if (!lock.owns_lock())
//			info.notify_cv.wait(lock, [&] { return !info.target_path.empty(); });
//
//		// Check for finish condition
//		if (info.finished && info.target_path.empty())
//			break;
//
//		// Take the target
//		if (target.empty() && !info.target_path.empty()) {
//			target = info.target_path;
//			info.target_path.clear();
//		}
//
//		info.busy = true;
//
//		lock.unlock();
//		info.dispatcher_cv->notify_one();
//
//		// Scan the target directory without holding the shared lock
//		std::vector<std::filesystem::path> local_dirs;
//		std::vector<std::filesystem::path> local_files;
//		try {
//			for (const auto& entry : std::filesystem::directory_iterator{ target }) {
//				std::error_code ec;
//				if (entry.is_directory(ec)) {
//					if (!ec) local_dirs.push_back(entry.path());
//				}
//				else {
//					if (!ec) local_files.push_back(entry.path());
//				}
//			}
//		}
//		catch (const std::filesystem::filesystem_error&) {
//			// ignore unreadable directories
//		}
//
//		// Merge results back into this seeker's state
//		if (!lock.try_lock())
//			info.notify_cv.wait(lock);
//		for (auto& d : local_dirs) info.discovered_directories.push_back(std::move(d));
//		for (auto& f : local_files) info.discovered_files.push_back(std::move(f));
//
//		info.busy = false;
//
//		// Self-assign next target if available
//		if (info.read_ind < info.discovered_directories.size() && info.target_path.empty())
//			target = info.discovered_directories[info.read_ind++];
//		else { target.clear(); lock.unlock(); }
//
//		// Notify main (dispatcher) that new directories are available
//		{
//			info.dispatcher_cv->notify_one();
//		}
//	}
//
//	// ensure main isn't left waiting
//	{
//		std::lock_guard<std::mutex> g(*info.dispatcher_mutex);
//		info.dispatcher_cv->notify_one();
//	}
//}
//
//int old_main_func() {
//	// const std::size_t thread_count{ std::max<std::size_t>(1, std::thread::hardware_concurrency()) };
//	const std::size_t thread_count{ 1 };
//	std::atomic<std::size_t> active_thread_count{ 0 };
//
//	std::mutex dispatcher_mutex;
//	std::condition_variable dispatcher_cv;
//
//	// store seeker_info objects by unique_ptr to avoid vector moving non-movable members
//	std::vector<std::unique_ptr<seeker_info>> infos;
//	infos.reserve(thread_count);
//	for (std::size_t i{}; i < thread_count; ++i) {
//		if (i == 0)
//			infos.emplace_back(std::make_unique<seeker_info>(std::filesystem::current_path(), &dispatcher_mutex, &dispatcher_cv));
//		else
//			infos.emplace_back(std::make_unique<seeker_info>(&dispatcher_mutex, &dispatcher_cv));
//	}
//
//	std::vector<std::thread> threads;
//	threads.reserve(thread_count);
//	for (std::size_t i{}; i < thread_count; ++i) {
//		threads.emplace_back(seek, std::ref(*infos[i])); // pass reference to the heap object
//		threads.back().detach();
//	}
//
//	// Main's pending queue of directories to assign to idle workers
//	std::deque<std::filesystem::path> pending;
//
//	// Seed by notifying the first worker that it has a target
//	{
//		std::lock_guard<std::mutex> lk(infos[0]->data_mutex);
//		infos[0]->notify_cv.notify_one();
//	}
//
//	// Main loop: drain discovered_directories from all infos, assign targets to idle workers
//	while (true) {
//		// Wait until a worker signals there's new data or everything is idle and done
//		{
//			std::unique_lock<std::mutex> glock(dispatcher_mutex);
//			dispatcher_cv.wait(glock);
//		}
//
//		// Drain discovered directories from each seeker into local pending queue
//		for (auto& infoPtr : infos) {
//			auto& info = *infoPtr;
//			std::lock_guard<std::mutex> lk(info.data_mutex);
//			while (info.read_ind < info.discovered_directories.size()) {
//				pending.push_back(std::move(info.discovered_directories[info.read_ind++]));
//			}
//		}
//
//		// Assign pending directories to any idle worker (target_path empty and not busy)
//		for (auto& infoPtr : infos) {
//			auto& info = *infoPtr;
//			std::lock_guard<std::mutex> lk(info.data_mutex);
//			if (!pending.empty() && info.target_path.empty()) {
//				info.target_path = std::move(pending.front());
//				pending.pop_front();
//				info.notify_cv.notify_one();
//			}
//		}
//
//		// Termination condition:
//		// - no pending work,
//		// - no thread is busy,
//		// - and no seeker has unassigned discovered_directories remaining
//		bool any_busy_or_unread = false;
//		for (auto& infoPtr : infos) {
//			auto& info = *infoPtr;
//			std::lock_guard<std::mutex> lk(info.data_mutex);
//			if (info.read_ind < info.discovered_directories.size()) { any_busy_or_unread = true; break; }
//			if (!info.target_path.empty()) { any_busy_or_unread = true; break; }
//			if (info.busy) { any_busy_or_unread = true; break; }
//		}
//
//		if (pending.empty() && !any_busy_or_unread) {
//			// signal finish to all workers
//			for (auto& infoPtr : infos) {
//				auto& info = *infoPtr;
//				std::lock_guard<std::mutex> lk(info.data_mutex);
//				info.finished = true;
//				info.notify_cv.notify_one();
//			}
//			break;
//		}
//	}
//
//	// Join workers
//	for (auto& t : threads) if (t.joinable()) t.join();
//
//	// Collect and print all discovered directories (drain remaining unread)
//	std::vector<std::filesystem::path> all_dirs;
//	for (auto& infoPtr : infos) {
//		auto& info = *infoPtr;
//		std::lock_guard<std::mutex> lk(info.data_mutex);
//		for (std::size_t i = info.read_ind; i < info.discovered_directories.size(); ++i)
//			all_dirs.push_back(info.discovered_directories[i]);
//	}
//
//	for (const auto& path : all_dirs) {
//		std::cout << path.string() << '\n';
//	}
//
//	return 0;
//}
//
//int main() {
//	std::filesystem::path target_path{ "E:/" };
//
//	recursive_iteration(target_path);
//
//	const std::size_t thread_count{ std::max<std::size_t>(1, std::thread::hardware_concurrency()) };
//	// const std::size_t thread_count{ 2 };
//	std::atomic<std::size_t> active_thread_count{ 0 };
//
//	std::mutex dispatcher_mutex;
//	std::condition_variable dispatcher_cv;
//	std::atomic<std::uint64_t> waiting_threads{ 0 };
//
//	/* store seeker_control_block objects by unique_ptr to avoid vector moving non-movable members */
//	std::vector<std::unique_ptr<seeker_control_block>> blocks;
//	blocks.reserve(thread_count);
//	for (std::size_t i{}; i < thread_count; ++i) {
//		if (i == 0)
//			blocks.emplace_back(std::make_unique<seeker_control_block>(target_path, &dispatcher_mutex, &dispatcher_cv, &waiting_threads));
//		else
//			blocks.emplace_back(std::make_unique<seeker_control_block>(&dispatcher_mutex, &dispatcher_cv, &waiting_threads));
//	}
//
//	std::vector<std::thread> threads;
//	threads.reserve(thread_count);
//
//	std::chrono::steady_clock::time_point start_time{ std::chrono::steady_clock::now() };
//
//	for (std::size_t i{}; i < thread_count; ++i) {
//		threads.emplace_back(seeker_thread, std::ref(*blocks[i])); /* pass reference to the heap object */
//		threads.back().detach();
//	}
//
//	/* Main's pending queue of directories to assign to idle workers */
//	std::deque<std::filesystem::path> pending;
//
//	/* Seed by notifying the first worker that it has a target */
//	{
//		/*
//		*   This is not need as the first seeker will both own it's mutex and have a target.
//		*   If the seeker_thread checks and finds it has a target, it will proceed without waiting.
//		*   Nor will the seeker_thread wait on the condition variable if it already owns the lock.
//		*   The lock here is redundant.
//		*/
//		std::lock_guard<std::mutex> lk(blocks[0]->seeker_mutex);
//		blocks[0]->seeker_cv.notify_one();
//	}
//
//
//	/* Main loop : drain discovered_directories from all blocks, assign targets to idle workers */
//	while (true) {
//		/* Wait until a worker signals there's new data or everything is idle and done */
//		{
//			std::unique_lock<std::mutex> lock(dispatcher_mutex);
//			dispatcher_cv.wait(lock/*, [&waiting_threads] { return waiting_threads.load() > 0; }*/);
//		}
//
//		/* Drain discovered directories from each seeker into local pending queue */
//		for (auto& scb_ptr : blocks) {
//			auto& scb = *scb_ptr;
//			std::lock_guard<std::mutex> scb_guard(scb.seeker_mutex);
//			while (scb.read_ind < scb.discovered_directories.size()) {
//				pending.push_back(scb.discovered_directories[scb.read_ind++]);
//			}
//		}
//
//		/* Assign pending directories to any idle worker(target_path empty and not busy) */
//		for (auto& scb_ptr : blocks) {
//			auto& scb = *scb_ptr;
//			std::lock_guard<std::mutex> scb_guard(scb.seeker_mutex);
//			if (!pending.empty() && scb.target_path.empty()) {
//				scb.target_path = std::move(pending.front());
//				pending.pop_front();
//				scb.seeker_cv.notify_one();
//			}
//		}
//
//		/*
//		*   Termination condition:
//		*   - no pending work,
//		*   - no thread is busy,
//		*   - and no seeker has unassigned discovered_directories remaining
//		*/
//		bool any_busy_or_unread{ false };
//		for (auto& scb_ptr : blocks) {
//			auto& scb = *scb_ptr;
//			std::lock_guard<std::mutex> scb_guard(scb.seeker_mutex);
//			if (scb.read_ind < scb.discovered_directories.size()) { any_busy_or_unread = true; break; }
//			if (!scb.target_path.empty()) { any_busy_or_unread = true; break; }
//			if (scb.busy) { any_busy_or_unread = true; break; }
//			any_busy_or_unread = false;
//		}
//
//		if (pending.empty() && !any_busy_or_unread) {
//			/* signal finish to all workers */
//			for (auto& scb_ptr : blocks) {
//				auto& scb = *scb_ptr;
//				std::lock_guard<std::mutex> scb_guard(scb.seeker_mutex);
//				scb.finished = true;
//				scb.seeker_cv.notify_one();
//			}
//			break;
//		}
//	}
//
//	std::chrono::steady_clock::time_point end_time{ std::chrono::steady_clock::now() };
//
//	/* Collect and print all discovered directories(drain remaining unread) */
//	std::size_t total_files{};
//	std::vector<std::filesystem::path> all_directories;
//	for (auto& scb_ptr : blocks) {
//		auto& scb = *scb_ptr;
//		std::lock_guard<std::mutex> scb_guard(scb.seeker_mutex);
//
//		std::cout
//			<< "Control Block [0x" << scb_ptr << "] contains:\n"
//			<< "        " << scb.discovered_directories.size() << " discovered directories\n"
//			<< "        " << scb.discovered_files.size() << " discovered files\n\n";
//
//		total_files += scb.discovered_files.size();
//
//		for (std::size_t ind{}; ind < scb.discovered_directories.size(); ++ind)
//			all_directories.push_back(std::move(scb.discovered_directories[ind]));
//	}
//
//	std::cout << "A total of " << all_directories.size() << " directories\n"
//		<< "A total of " << total_files << " files\n"
//		<< "Elapsed time: "
//		<< std::chrono::duration_cast<std::chrono::microseconds>(end_time - start_time).count()
//		<< " microseconds\n";
//
//	//for (const auto& path : all_directories) {
//	//    std::cout << path.string() << '\n';
//	//}
//
//	return 0;
//}