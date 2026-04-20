#pragma once
#include <atomic>
#include <thread>
#include <algorithm>
#include <random>
#include <future>
#include <iostream>
#include <chrono>
inline long long powmod(long long base, long long exp, long long mod) {
	long long result = 1;
	base %= mod;
	while(exp > 0) {
		if (exp & 1)
			result = (result * base) % mod;
		base = (base * base) % mod;
		exp >>= 1;
	}
	return result;
}
class Lab3 {
	private:
		std::mutex coutMutex;
		int countNumber = 0;
		void factorize(long long n, long long& d, int& s);
		bool single_base_test(long long n, long long a, long long d, int s);
		bool is_simple_number(long long n, int iterations = 5);
	public:
		Lab3() = default;
		~Lab3() = default;
		void run();
};
