#pragma once
#include <queue>
#include <random>
#include <thread>
#include <mutex>
#include <iostream>
#include <condition_variable>

class ProducesConsumer {
	private:
		std::queue<uint32_t> tasks;
		std::random_device rd;
		std::unique_ptr<std::mt19937> gen;
		std::unique_ptr<std::uniform_int_distribution<uint32_t>> dist;
		std::mutex taskMutex;
		std::mutex coutMutex;

		std::thread producerThread;
		std::vector<std::thread> consumerThreads;
		std::recursive_mutex rm;

		std::condition_variable cv;
		bool taskInQueue = false;
		bool finished = false;

		void producer();
		void consumer();
		void loging();
		void loging2();
	public:
		void init();
		void run(size_t num);
		ProducesConsumer() = default;
		~ProducesConsumer();
};
