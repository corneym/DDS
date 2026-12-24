/*
 * DDSBenchmark.cpp
 *
 * Purpose:
 *   Compare the correctness and performance of different
 *   DDS threading implementations and thread counts.
 *
 *   Generate reproducible random bridge deals using a
 *   specified seed to ensure identical benchmark inputs.
 *
 * Created: 24 December 2026
 * Author: Malcolm Corney
 */

#include <algorithm>
#include <array>
#include <chrono>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>

#include "DDSLibrary.h"

constexpr unsigned baselineSeed = 20261218u;
constexpr int batchSize = 32;
constexpr int batchesPerTrial = 10;
constexpr int dealsPerTrial = batchSize * batchesPerTrial;

// Clock used for performance measurements
using Clock = std::chrono::steady_clock;

// Generate a random deal in DDS binary format
ddTableDeal generateDeal(std::mt19937 &generator) {

	// create a deck
	std::array<unsigned, 52> deck { };
	std::iota(deck.begin(), deck.end(), 0u);

	// shuffle
	std::shuffle(deck.begin(), deck.end(), generator);

	// initialise all sixteen suit holdings to zero
	ddTableDeal deal { };

	for (unsigned i = 0; i < deck.size(); ++i) {
		// position determines the hand
		const unsigned hand = i / 13;
		// card identity determines the suit and rank
		const unsigned card = deck[i];
		const unsigned suit = card / 13;
		const unsigned rank = 2 + card % 13;

		// DDS uses bits 2 to 14 for ranks two through Ace
		deal.cards[hand][suit] |= 1u << rank;
	}
	return deal;
}

// Compare the calculated results with the reference CSV file
void compareResults(const ddTablesRes &results,
		const std::filesystem::path &path) {
	std::ifstream reference(path);

	if (!reference)
		throw std::runtime_error("Cannot open " + path.string());

	// Read and compare one row of the reference file
	auto checkRow = [&reference](const std::string &actual) {
		std::string expected;

		if (!std::getline(reference, expected))
			throw std::runtime_error("Cannot read reference row for " + actual);

		// Accept both Windows and Unix line endings
		if (!expected.empty() && expected.back() == '\r')
			expected.pop_back();

		if (expected != actual)
			throw std::runtime_error(
					"Archived " + expected + " | Calculated " + actual);
	};

	// Verify the CSV header
	checkRow("deal,strain,declarer,tricks");

	// Compare every calculated trick count
	for (int i = 0; i < batchSize; ++i)
		for (int s = 0; s < DDS_STRAINS; ++s)
			for (int h = 0; h < DDS_HANDS; ++h) {
				std::ostringstream row;

				row << i + 1 << ',' << "SHDCN"[s] << ',' << "NESW"[h] << ','
						<< results.results[i].resTable[s][h];

				checkRow(row.str());
			}

	// Ensure the reference file contains no additional results
	std::string extra;

	if (std::getline(reference, extra) || reference.bad())
		throw std::runtime_error(
				"Unexpected data or read error after the last result");
}

// Generate a complete batch of random deals
ddTableDeals generateBatch(std::mt19937 &generator) {
	ddTableDeals batch { };
	batch.noOfTables = batchSize;

	for (int i = 0; i < batch.noOfTables; ++i) {
		batch.deals[i] = generateDeal(generator);
	}

	return batch;
}

int main(int argc, char *argv[])
try {
	// Specify the DDS library to examine
	const std::filesystem::path dllPath =
			argc > 1 ? argv[1] : "D:/git/DDS/lib/dds.dll";

	// Load the library and its configuration
	const DDSLibrary dds(dllPath.c_str());

	// Allow an optional thread count to be specified
	int requestedThreads = 0;
	if (argc > 3)
	{
	    std::istringstream argument(argv[3]);
	    if (!(argument >> requestedThreads) ||
	        !argument.eof() || requestedThreads < 1)
	    {
	        throw std::invalid_argument("Invalid thread count");
	    }
	    dds.setMaxThreads(requestedThreads);
	}

	// Retrieve the actual DDS configuration
	const DDSInfo info = dds.getInfo();

	// Ensure DDS honoured the requested thread count
	if (requestedThreads > 0 &&
	    info.noOfThreads != requestedThreads)
	{
	    throw std::runtime_error(
	        "DDS did not configure the requested thread count");
	}

	// Keep standard output in the archived format
	std::cerr << "DLL: " << dllPath << std::endl;
	std::cerr << "Threading code: " << info.threading << std::endl;
	std::cerr << "Configured threads: " << info.noOfThreads << std::endl;

	// initialise random number generator
	std::mt19937 generator(baselineSeed);

	// Generate and solve an untimed warm-up deal
	const ddTableDeal warmupDeal = generateDeal(generator);
	const ddTableResults warmupResults = dds.calculateTable(warmupDeal);

	// Display tthe double dummy results
	const char *strains[] = { "S", "H", "D", "C", "NT" };

	std::cerr << "Warm-up deal" << std::endl;
	std::cerr << "       N   E   S   W" << std::endl;
	for (int s = 0; s < DDS_STRAINS; ++s) {
		std::cerr << std::setw(4) << strains[s];
		for (int h = 0; h < DDS_HANDS; ++h) {
			std::cerr << std::setw(4) << warmupResults.resTable[s][h];
		}
		std::cerr << std::endl;
	}

	// Generate all benchmark deals before timing begins
	std::array<ddTableDeals, batchesPerTrial> batches { };
	for (auto &currentBatch : batches) {
		currentBatch = generateBatch(generator);
	}
	std::cerr << "Batches generated: " << batchesPerTrial << std::endl;
	std::cerr << "Deals generated: " << dealsPerTrial << std::endl;

	// Accumulate calculation time across all batches
	std::chrono::duration<double> elapsed{};
	int count = 0;

	for (int b = 0; b < batchesPerTrial; ++b)
	{
	    // Preserve the original generated deals
	    auto batch = batches[b];

	    // Prepare the results structure
	    ddTablesRes results{};

	    // Mark every expected result as uncalculated
	    for (int i = 0; i < batchSize; ++i)
	        for (auto& strain : results.results[i].resTable)
	            for (auto& tricks : strain)
	                tricks = -1;

	    // Measure the batch calculation time
	    const auto start = Clock::now();
	    dds.calculateAllTables(batch, results);
	    const auto finish = Clock::now();
	    elapsed += finish - start;

	    // Verify every trick count
	    for (int i = 0; i < batchSize; ++i)
	    {
	        for (const auto& strain : results.results[i].resTable)
	        {
	            for (int tricks : strain)
	            {
	                if (tricks < 0 || tricks > 13)
	                {
	                    std::cerr << "Invalid trick count in batch "
	                              << b + 1 << ", deal " << i + 1
	                              << std::endl;
	                    return 1;
	                }
	                ++count;
	            }
	        }
	    }

	    // Compare the first batch with the archived reference
	    if (b == 0 && argc > 2)
	    {
	        compareResults(results, argv[2]);
	        std::cerr << "PASS - First batch matches the reference."
	                  << std::endl;
	    }
	}

	// Report performance after successful validation
	std::cerr << "Valid trick counts: " << count << std::endl;
	std::cerr << std::fixed << std::setprecision(6);
	std::cerr << "Elapsed time: " << elapsed.count()
	          << " seconds" << std::endl;
	std::cerr << "Deals per second: "
	          << dealsPerTrial / elapsed.count() << std::endl;

	return 0;
}
catch (const std::exception &error) {
	std::cerr << error.what() << std::endl;
	return 1;
}
