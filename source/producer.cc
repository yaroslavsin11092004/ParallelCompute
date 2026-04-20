#include "producer.h"
#include <chrono>
#include <mutex>
#include <random>

void ProducesConsumer::producer() {
	while(!finished) {
	std::unique_lock<std::mutex> lock(taskMutex);
	uint32_t task = dist->operator()(*gen);
	tasks.push(task);
	{
		std::lock_guard<std::mutex> coutLock(coutMutex);
		std::cout << "Producer add task: " << task << std::endl;
	}
	lock.unlock();
	cv.notify_one();
	std::this_thread::sleep_for(std::chrono::milliseconds(100));
	}
}
void ProducesConsumer::loging() {
	std::lock_guard<std::recursive_mutex> lock(rm);
	loging2();
}
void ProducesConsumer::loging2() {
	std::lock_guard<std::recursive_mutex> lock(rm);
	{
		std::lock_guard<std::mutex>coutLock(coutMutex);
		std::cout << "ЛОГИРОВАНИЕ НЕПОНЯТНО ЗАЧЕМ" << std::endl;
	}
}
void ProducesConsumer::consumer() {
	while(true) {
		std::unique_lock<std::mutex> lock(taskMutex);
		cv.wait(lock, [&] { return !tasks.empty(); });
		if (!tasks.empty()) {
			uint32_t value = tasks.front();
			tasks.pop();
			{
				std::lock_guard<std::mutex>coutLock(coutMutex);
				std::cout << "Пользователь::" << std::this_thread::get_id() << " получил задачу: " << value << std::endl;
				std::cout << "Результат: " << value << 2 << std::endl;
			}
			loging();
			lock.unlock();
			cv.notify_one();
			std::this_thread::sleep_for(std::chrono::milliseconds(150));
		} else if (finished && tasks.empty()) {
			break;
		}
	}
}

void ProducesConsumer::init() {
	gen = std::make_unique<std::mt19937>(rd());
	dist = std::make_unique<std::uniform_int_distribution<uint32_t>>(0,20);
}

void ProducesConsumer::run(size_t num) {
	producerThread = std::thread([&]{producer();});
	consumerThreads.resize(num);
	for (size_t i = 0; i < num; i++) {
		consumerThreads[i] = std::thread([&]{consumer();});
	}
		if (producerThread.joinable())
		producerThread.join();
	for (auto& th : consumerThreads)
		if (th.joinable())
			th.join();
}

ProducesConsumer::~ProducesConsumer() {
	finished = true;
}
