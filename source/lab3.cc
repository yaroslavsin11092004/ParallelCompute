#include "lab3.h"
#include <chrono>
#include <future>
#include <random>
#include <thread>
void Lab3::factorize(long long n, long long& d, int& s) {
	s = 0;
	d = n - 1;
	while(d % 2 == 0) {
		d /= 2;
		s++;
	}
}
bool Lab3::single_base_test(long long n, long long a, long long d, int s) {
	long long x = powmod(a,d,n);
	if (x == 1 || x == n - 1)
		return true;
	for (int r = 1; r < s; r++) {
		x = (x * x) % n;
		if (x == n - 1)
			return true;
		if (x == 1)
			return false;
	}
	return false;
}
bool Lab3::is_simple_number(long long n, int iterations) {
	if (n < 2) return false;
	if (n == 2 || n == 3) return true;
	if (n % 2 == 0) return false;
	long long d;
	int s;
	factorize(n, d,s);
	std::random_device rd;
	std::mt19937 gen(rd());
	std::uniform_int_distribution<long long>dist(2, n - 2);
	for (int i = 0; i < iterations; i++) {
		long long a = dist(gen);
		if (!single_base_test(n,a,d,s))
			return false;
	}
	return true;
}
void Lab3::run() {
	for (size_t i = 0; i < 10; i++) {
		auto resultPromise = std::promise<int>();
		auto resultFuture = resultPromise.get_future();
		auto thread1 = std::thread([resultPromise = std::move(resultPromise), this] mutable {
			std::random_device rd;
			std::mt19937 gen(rd());
			std::uniform_int_distribution<long long> dist(5, 100);
			long long size = dist(gen);
			int result;
			for (long long i = 0; i < size; i++) {
				auto n = dist(gen);
				if (is_simple_number(n)) {
					result++;
					{
						std::lock_guard<std::mutex>lock(coutMutex);
						std::cout << "Число: " << n << " простое"<< std::endl;
						std::this_thread::sleep_for(std::chrono::milliseconds(10));
					}
				} else {
					{
						std::lock_guard<std::mutex>lock(coutMutex);
						std::cout << "Число: " << n << " не простое" << std::endl;
						std::this_thread::sleep_for(std::chrono::milliseconds(10));
					}
				}
			}
			resultPromise.set_value(result);
		});
		while(true) {
			if (resultFuture.wait_for(std::chrono::milliseconds(0)) == std::future_status::ready) {
				countNumber += resultFuture.get();
				break;
			} else {
				{
					std::lock_guard<std::mutex> lock(coutMutex);
					std::cout << "Мы в ождиании" << std::endl;
				}
			}
		}
		thread1.join();
		std::cout << "Результат: " << countNumber << std::endl;
	}
}
