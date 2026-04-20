#pragma once
#include <thread>
#include <mutex>
#include <functional>
#include <queue>
#include <iostream>
class ThreadEvent {
	private:
		std::mutex mtx;
		std::condition_variable cv;
		int signaled = 0;
		int activeThreads = 0;
		const int totalThreads;
		int waitingThreads = 0;
		std::mutex& coutMutex;
		bool allDone = false;
	public:
		ThreadEvent(int numThreads, std::mutex& coutMutex): totalThreads(numThreads), coutMutex(coutMutex){}
		~ThreadEvent() =default;
		void wait() {
			std::unique_lock<std::mutex>lock(mtx);
			waitingThreads++;
			cv.wait(lock, [this] { return signaled > 0 || allDone; });
			if (allDone) {
				waitingThreads--;
				return;
			}
			signaled--;
			waitingThreads--;
			activeThreads++;
			{
				std::lock_guard<std::mutex>coutLock(coutMutex);
				std::cout << "Поток " << std::this_thread::get_id() << " проснулся и работает... Активных: " << activeThreads << "/" << totalThreads << std::endl;
			}
			if (activeThreads == totalThreads) {
				allDone = true;
				lock.unlock();
				cv.notify_all();
			}
		}
		void signaled_one() {
			std::lock_guard<std::mutex> lock(mtx);
			if (waitingThreads > 0 && !allDone) {
				signaled++;
				{
					std::lock_guard<std::mutex>coutLock(coutMutex);
					std::cout << "Сигнал отправлен одному потоку!" << std::endl;
				}
				cv.notify_one();
			} 
			if (allDone && waitingThreads > 0) {
				allDone = false;
				activeThreads =0;
				std::lock_guard<std::mutex>coutLock(coutMutex);
				std::cout << "Состояние сброшено для новых задач" << std::endl;
			}else {
				std::lock_guard<std::mutex> coutLock(coutMutex);
				std::cout << "Нет ожидающих потоков - все пашут на шахте..." << std::endl;
			}
		}
		void wait_until_all_done() {
			std::unique_lock<std::mutex>lock(mtx);
			cv.wait(lock, [this]{return allDone;});
			{
				std::lock_guard<std::mutex>coutLock(coutMutex);
				std::cout << "Все потоки отпахали..." << std::endl;
			}
			allDone = false;
			activeThreads = 0;
		}
		void reset() {
			std::lock_guard<std::mutex>lock(mtx);
			signaled = false;
			activeThreads = 0;
			waitingThreads = 0;
			allDone = false;
		}
};
class ThreadPool {
	private:
		std::queue<std::function<void()>> tasksQueue;
		std::mutex mtx;
		std::mutex& coutMutex;
		std::vector<std::thread> workerThreads;
		std::thread managerThread;
		ThreadEvent event;
		std::atomic<bool> finished{false};
		std::atomic<bool> managerKill{false};
		
		void worker_function() {
			while(!finished) {
				event.wait();
				if (finished)
					break;
				std::function<void()> task;
				{
					std::lock_guard<std::mutex>lock(mtx);
					if (!tasksQueue.empty()) {
						task = std::move(tasksQueue.front());
						tasksQueue.pop();
					}
				}
				if (task) {
					task();
					{
						std::lock_guard<std::mutex> lock(coutMutex);
						std::cout << "Поток " << std::this_thread::get_id() << " вернулся с черных работ" << std::endl;
					}
				} else { 
					continue;
				}
			}
		}
		void manager_function() {
			while(!managerKill) {
				if (managerKill)
					break;
				bool hasTask = false;
				{
					std::lock_guard<std::mutex> lock(mtx);
					hasTask = !tasksQueue.empty();
				}
				if (hasTask) {
					{
						std::lock_guard<std::mutex> coutLock(coutMutex);
						std::cout << "Прораб обнаружил задачу, пинает поток..." << std::endl;
					}
					event.signaled_one();
				}
				std::this_thread::sleep_for(std::chrono::milliseconds(10));
			}
		}
	public:
		ThreadPool(size_t threadNum, std::mutex& coutMutex) : event(threadNum, coutMutex), coutMutex(coutMutex) {
			for (size_t i = 0; i < threadNum; i++) {
				workerThreads.emplace_back([this] { worker_function(); });
			}
			managerThread = std::thread([this] { manager_function(); });
			{
				std::lock_guard<std::mutex> coutLock(coutMutex);
				std::cout << "Бригада отправлена в шахту, можно озадачивать..." << std::endl;
			}
		}
		~ThreadPool() {
			managerKill = true;
			if (managerThread.joinable())
				managerThread.join();
			finished = true;
			for (size_t i = 0; i < workerThreads.size(); i++)
				event.signaled_one();
			event.wait_until_all_done();
			for (auto& worker : workerThreads) {
				if (worker.joinable())
					worker.join();
			}
		}
		void add_task(std::function<void()>&& task) {
			{
				std::lock_guard<std::mutex> lock(mtx);
				tasksQueue.push(std::move(task));
			}
			{
				std::lock_guard<std::mutex> coutLock(coutMutex);
				std::cout << "Задача добавлена в очередь" << std::endl;
			}
		}
};
