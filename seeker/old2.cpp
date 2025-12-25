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
//#include <utility>
//#include <algorithm>
//#include <memory>
//#include <chrono>
//#include <semaphore>
//
//struct seeker_control_block {
//    std::filesystem::path target_path;
//    std::vector<std::filesystem::path> discovered_directories;
//    std::vector<std::filesystem::path> discovered_files;
//    std::size_t read_ind{ 0 };
//
//    std::mutex seeker_mutex;                  /* Protects this seekers state */
//    std::condition_variable seeker_cv;
//    bool finished{ false };
//    bool busy{ false };
//
//    std::mutex* dispatcher_mutex;
//    std::condition_variable* dispatcher_cv;
//    std::atomic<std::uint64_t>* waiting_threads;
//
//    seeker_control_block() = default;
//    seeker_control_block(
//        const std::filesystem::path& target_path,
//        std::mutex* dispatcher_mutex,
//        std::condition_variable* dispatcher_cv,
//        std::atomic<std::uint64_t>* waiting_threads) :
//        target_path(target_path),
//        dispatcher_mutex(dispatcher_mutex),
//        dispatcher_cv(dispatcher_cv),
//        waiting_threads(waiting_threads) {
//    }
//    seeker_control_block(
//        std::mutex* dispatcher_mutex,
//        std::condition_variable* dispatcher_cv,
//        std::atomic<std::uint64_t>* waiting_threads) :
//        dispatcher_mutex(dispatcher_mutex),
//        dispatcher_cv(dispatcher_cv),
//        waiting_threads(waiting_threads) {
//    }
//
//};
//
//void seeker_thread(seeker_control_block& scb) {
//    std::unique_lock<std::mutex> lock(scb.seeker_mutex);
//
//    std::filesystem::path target{};
//
//    while (true) {
//        /* Determine if thread owns lock */
//        if (!lock.owns_lock()) {
//            lock.lock();
//            //(*scb.waiting_threads)++;
//            scb.dispatcher_cv->notify_one();
//            scb.seeker_cv.wait(lock, [&] { return !target.empty() || !scb.target_path.empty() || scb.finished; });
//            //(*scb.waiting_threads)--;
//        }
//
//        /* Termination condition */
//        if (scb.finished && scb.target_path.empty())
//            break;
//
//        /* Move target_path to local variable */
//        if (target.empty() && !scb.target_path.empty()) {
//            target = scb.target_path;
//            scb.target_path.clear();
//        }
//
//        /* Mark as busy */
//        scb.busy = true;
//        lock.unlock();
//        scb.dispatcher_cv->notify_one();
//
//        /* Perform work */
//        std::vector<std::filesystem::path> local_directories;
//        std::vector<std::filesystem::path> local_files;
//        try {
//            for (const auto& entry : std::filesystem::directory_iterator{ target }) {
//                std::error_code ec;
//                if (entry.is_directory(ec)) {
//                    if (!ec) local_directories.push_back(entry.path());
//                }
//                else {
//                    if (!ec) local_files.push_back(entry.path());
//                }
//            }
//        }
//        catch (const std::filesystem::filesystem_error&) {
//            /* ignore unreadable directories */
//        }
//
//        /* Update shared state */
//        lock.lock();
//        for (auto& d : local_directories) scb.discovered_directories.push_back(std::move(d));
//        for (auto& f : local_files) scb.discovered_files.push_back(std::move(f));
//
//        /* Self-Assign next target if dispatcher did not */
//        if (scb.read_ind < scb.discovered_directories.size() && scb.target_path.empty()) {
//            target = scb.discovered_directories[scb.read_ind++];
//            continue;
//        }
//
//        target.clear();
//
//        /* Mark as not Busy */
//        scb.busy = false;
//        lock.unlock();
//        scb.dispatcher_cv->notify_one();
//    }
//}
//
//void recursive_iteration(const std::filesystem::path& target_path)
//{
//    namespace fs = std::filesystem;
//
//    std::size_t directory_count = 0;
//    std::size_t file_count = 0;
//
//    const auto start_time = std::chrono::steady_clock::now();
//
//    std::error_code ec;
//    fs::recursive_directory_iterator it(
//        target_path,
//        fs::directory_options::skip_permission_denied,
//        ec
//    );
//
//    for (const fs::directory_entry& entry : it) {
//        if (entry.is_directory(ec)) {
//            if (!ec) {
//                ++directory_count;
//            }
//        }
//        else if (entry.is_regular_file(ec)) {
//            if (!ec) {
//                ++file_count;
//            }
//        }
//    }
//
//    const auto end_time = std::chrono::steady_clock::now();
//
//    std::cout << "recursive_iteration : Finished\n"
//        << "A total of " << directory_count << " directories were discovered\n"
//        << "A total of " << file_count << " files were discovered\n"
//        << "Elapsed time: "
//        << std::chrono::duration_cast<std::chrono::microseconds>(
//            end_time - start_time).count()
//        << " microseconds\n\n";
//}
//
//struct smph_seeker_control_block {
//    std::filesystem::path target_path;
//    std::vector<std::filesystem::path> discovered_directories;
//    std::vector<std::filesystem::path> discovered_files;
//    std::size_t read_ind{ 0 };
//
//    std::counting_semaphore<> seeker_semaphore{ 1 };
//    std::condition_variable seeker_cv;
//    bool finished{ false };
//    bool busy{ false };
//
//    std::mutex* dispatcher_mutex;
//    std::condition_variable* dispatcher_cv;
//    std::atomic<std::uint64_t>* waiting_threads;
//
//    smph_seeker_control_block() = default;
//    smph_seeker_control_block(
//        const std::filesystem::path& target_path,
//        std::mutex* dispatcher_mutex,
//        std::condition_variable* dispatcher_cv,
//        std::atomic<std::uint64_t>* waiting_threads)
//        :
//        target_path(target_path),
//        dispatcher_mutex(dispatcher_mutex),
//        dispatcher_cv(dispatcher_cv),
//        waiting_threads(waiting_threads)
//    {
//    }
//    smph_seeker_control_block(
//        std::mutex* dispatcher_mutex,
//        std::condition_variable* dispatcher_cv,
//        std::atomic<std::uint64_t>* waiting_threads)
//        :
//        dispatcher_mutex(dispatcher_mutex),
//        dispatcher_cv(dispatcher_cv),
//        waiting_threads(waiting_threads)
//    {
//    }
//
//};
//
//void smph_seeker_thread(smph_seeker_control_block& scb) {
//
//    std::filesystem::path target{};
//
//    while (true) {
//        if (target.empty())
//            scb.seeker_semaphore.acquire();
//
//        /* Termination condition */
//        if (scb.finished && scb.target_path.empty()) {
//            scb.seeker_semaphore.release();
//            break;
//        }
//
//        /* Move target_path to local variable */
//        if (target.empty() && !scb.target_path.empty()) {
//            target = scb.target_path;
//            scb.target_path.clear();
//        }
//
//        /* Mark as busy */
//        if (!target.empty()) scb.busy = true;
//        else {
//            scb.busy = false;
//            scb.seeker_semaphore.release();
//            // std::this_thread::sleep_for(std::chrono::milliseconds(1));
//            continue;
//        }
//        scb.seeker_semaphore.release();
//        scb.dispatcher_cv->notify_one();
//
//        /* Perform work */
//        std::vector<std::filesystem::path> local_directories;
//        std::vector<std::filesystem::path> local_files;
//        try {
//            for (const auto& entry : std::filesystem::directory_iterator{ target }) {
//                std::error_code ec;
//                if (entry.is_directory(ec)) {
//                    if (!ec) local_directories.push_back(entry.path());
//                }
//                else {
//                    if (!ec) local_files.push_back(entry.path());
//                }
//            }
//        }
//        catch (const std::filesystem::filesystem_error&) {
//            /* ignore unreadable directories */
//        }
//
//        /* Update shared state */
//        scb.seeker_semaphore.acquire();
//        for (auto& d : local_directories) scb.discovered_directories.push_back(std::move(d));
//        for (auto& f : local_files) scb.discovered_files.push_back(std::move(f));
//
//        /* Self-Assign next target if dispatcher did not */
//        if (scb.read_ind < scb.discovered_directories.size() && scb.target_path.empty()) {
//            target = scb.discovered_directories[scb.read_ind++];
//            continue;
//        }
//
//        target.clear();
//
//        /* Mark as not Busy */
//        scb.busy = false;
//        scb.seeker_semaphore.release();
//        scb.dispatcher_cv->notify_one();
//    }
//}
//
//int main() {
//    std::filesystem::path target_path{ "E:/" };
//
//    recursive_iteration(target_path);
//
//    const std::size_t thread_count{ std::max<std::size_t>(1, std::thread::hardware_concurrency()) };
//    //const std::size_t thread_count{ 2 };
//    std::atomic<std::size_t> active_thread_count{ 0 };
//
//    std::mutex dispatcher_mutex;
//    std::condition_variable dispatcher_cv;
//    std::atomic<std::uint64_t> waiting_threads{ 0 };
//
//    /* store seeker_control_block objects by unique_ptr to avoid vector moving non-movable members */
//    std::vector<std::unique_ptr<smph_seeker_control_block>> blocks;
//    blocks.reserve(thread_count);
//    for (std::size_t i{}; i < thread_count; ++i) {
//        if (i == 0)
//            blocks.emplace_back(std::make_unique<smph_seeker_control_block>(target_path, &dispatcher_mutex, &dispatcher_cv, &waiting_threads));
//        else
//            blocks.emplace_back(std::make_unique<smph_seeker_control_block>(&dispatcher_mutex, &dispatcher_cv, &waiting_threads));
//    }
//
//    std::vector<std::thread> threads;
//    threads.reserve(thread_count);
//
//    std::chrono::steady_clock::time_point start_time{ std::chrono::steady_clock::now() };
//
//    for (std::size_t i{}; i < thread_count; ++i) {
//        threads.emplace_back(smph_seeker_thread, std::ref(*blocks[i])); /* pass reference to the heap object */
//        threads.back().detach();
//    }
//
//    /* Main's pending queue of directories to assign to idle workers */
//    std::deque<std::filesystem::path> pending;
//
//    /* Seed by notifying the first worker that it has a target */
//  //  {
//  //      /*
//  //      *   This is not need as the first seeker will both own it's mutex and have a target.
//        //*   If the seeker_thread checks and finds it has a target, it will proceed without waiting.
//        //*   Nor will the seeker_thread wait on the condition variable if it already owns the lock.
//        //*   The lock here is redundant.
//  //      */
//  //      std::lock_guard<std::mutex> lk(blocks[0]->seeker_mutex);
//  //      blocks[0]->seeker_cv.notify_one();
//  //  }
//
//
//    /* Main loop : drain discovered_directories from all blocks, assign targets to idle workers */
//    while (true) {
//        /* Wait until a worker signals there's new data or everything is idle and done */
//        {
//            std::unique_lock<std::mutex> lock(dispatcher_mutex);
//            dispatcher_cv.wait(lock/*, [&waiting_threads] { return waiting_threads.load() > 0; }*/);
//        }
//
//        /* Drain discovered directories from each seeker into local pending queue */
//        for (auto& scb_ptr : blocks) {
//            auto& scb = *scb_ptr;
//            scb.seeker_semaphore.acquire();
//            while (scb.read_ind < scb.discovered_directories.size()) {
//                pending.push_back(scb.discovered_directories[scb.read_ind++]);
//            }
//            scb.seeker_semaphore.release();
//        }
//
//        /* Assign pending directories to any idle worker(target_path empty and not busy) */
//        for (auto& scb_ptr : blocks) {
//            auto& scb = *scb_ptr;
//            scb.seeker_semaphore.acquire();
//            if (!pending.empty() && scb.target_path.empty()) {
//                scb.target_path = std::move(pending.front());
//                pending.pop_front();
//                scb.seeker_cv.notify_one();
//            }
//            scb.seeker_semaphore.release();
//        }
//
//        /*
//        *   Termination condition:
//        *   - no pending work,
//        *   - no thread is busy,
//        *   - and no seeker has unassigned discovered_directories remaining
//        */
//        bool any_busy_or_unread{ false };
//        for (auto& scb_ptr : blocks) {
//            auto& scb = *scb_ptr;
//            scb.seeker_semaphore.acquire();
//            if (scb.read_ind < scb.discovered_directories.size()) { scb.seeker_semaphore.release(); any_busy_or_unread = true; break; }
//            if (!scb.target_path.empty()) { scb.seeker_semaphore.release(); any_busy_or_unread = true; break; }
//            if (scb.busy) { scb.seeker_semaphore.release(); any_busy_or_unread = true; break; }
//            any_busy_or_unread = false;
//            scb.seeker_semaphore.release();
//        }
//
//        if (pending.empty() && !any_busy_or_unread) {
//            /* signal finish to all workers */
//            for (auto& scb_ptr : blocks) {
//                auto& scb = *scb_ptr;
//                scb.seeker_semaphore.acquire();
//                scb.finished = true;
//                scb.seeker_cv.notify_one();
//                scb.seeker_semaphore.release();
//            }
//            break;
//        }
//    }
//
//    std::chrono::steady_clock::time_point end_time{ std::chrono::steady_clock::now() };
//
//    /* Collect and print all discovered directories(drain remaining unread) */
//    std::size_t total_files{};
//    std::vector<std::filesystem::path> all_directories;
//    for (auto& scb_ptr : blocks) {
//        auto& scb = *scb_ptr;
//        scb.seeker_semaphore.acquire();
//
//        std::cout
//            << "Control Block [0x" << scb_ptr << "] contains:\n"
//            << "        " << scb.discovered_directories.size() << " discovered directories\n"
//            << "        " << scb.discovered_files.size() << " discovered files\n\n";
//
//        total_files += scb.discovered_files.size();
//
//        for (std::size_t ind{}; ind < scb.discovered_directories.size(); ++ind)
//            all_directories.push_back(std::move(scb.discovered_directories[ind]));
//
//        scb.seeker_semaphore.release();
//    }
//
//    std::cout << "A total of " << all_directories.size() << " directories\n"
//        << "A total of " << total_files << " files\n"
//        << "Elapsed time: "
//        << std::chrono::duration_cast<std::chrono::microseconds>(end_time - start_time).count()
//        << " microseconds\n";
//
//    //for (const auto& path : all_directories) {
//    //    std::cout << path.string() << '\n';
//    //}
//
//    return 0;
//}