#include <filesystem>
#include <iostream>
#include <string>
#include <vector>
#include <deque>
#include <mutex>
#include <thread>
#include <atomic>
#include <cstdint>
#include <condition_variable>
#include <functional>
#include <system_error>
#include <utility>
#include <algorithm>
#include <memory>
#include <chrono>
#include <semaphore>
#include <iostream>

struct seeker_control_block {
	std::filesystem::path target_path;
};

struct element_block {
	std::uint64_t element_mask;

	element_block* next;
};

struct combination_bitmask {
	std::uint64_t elements;
	std::uint64_t combination_length;
};

int main() {

	std::uint64_t elements{ 9 };
	std::uint64_t combination_length{ 3 };

	std::vector<std::uint64_t> combination(combination_length);
	std::uint64_t cur_ind{ combination_length - 1 };

	/* Initilize the combination */
	for (std::size_t ind{}; ind < combination_length; ind++) combination[ind] = ind + 1;
	for (std::size_t ind{}; ind < combination_length; ind++) std::cout << combination[ind];
	std::cout << "\n";

	while(true) {
		if (combination[cur_ind] < elements - ((combination_length - 1) - cur_ind)) {
			combination[cur_ind]++;

			for (std::size_t ind{}; ind < combination_length; ind++) std::cout << combination[ind];
			std::cout << "\n";
		}
		else {

			for (;cur_ind;) {
				cur_ind--;
				if (combination[cur_ind] < elements - ((combination_length - 1) - cur_ind)) break;
			}
			
			combination[cur_ind]++;

			for (;cur_ind < combination_length - 1;) {
				cur_ind++;
				combination[cur_ind] = combination[cur_ind - 1] + 1;
			}

			for (std::size_t ind{}; ind < combination_length; ind++) std::cout << combination[ind];
			std::cout << "\n";

			if (combination[0] >= elements - (combination_length - 1)) break;
		}
	}


	return 0;
}