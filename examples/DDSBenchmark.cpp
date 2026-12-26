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
#include <span>
#include <sstream>
#include <stdexcept>
#include <string>

#include "DDSLibrary.h"

// Reproducible seeds for independent benchmark datasets
constexpr std::array<unsigned, 5> seeds { 20261218u, 20261219u, 20261220u,
		20261221u, 20261222u };
constexpr int batchSize = 32;
constexpr int batchesPerTrial = 10;
constexpr int dealsPerTrial = batchSize * batchesPerTrial;

// Clock used for performance measurements
using Clock = std::chrono::steady_clock;

// Results of one complete benchmark trial
struct TrialResult {
	std::array<ddTableResults, dealsPerTrial> tables { };
	std::chrono::duration<double> elapsed { };
	int validCount = 0;
};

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
void compareResults(std::span<const ddTableResults> results,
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
	for (std::size_t i = 0; i < results.size(); ++i)
		for (int s = 0; s < DDS_STRAINS; ++s)
			for (int h = 0; h < DDS_HANDS; ++h) {
				std::ostringstream row;

				row << i + 1 << ',' << "SHDCN"[s] << ',' << "NESW"[h] << ','
						<< results[i].resTable[s][h];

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

// Complete collection of deals for one benchmark seed
struct BenchmarkDeals {
	ddTableDeal warmupDeal { };
	std::array<ddTableDeals, batchesPerTrial> batches { };
};

// Generate reproducible benchmark deals for a specified seed
BenchmarkDeals generateDeals(unsigned seed) {
	std::mt19937 generator(seed);
	BenchmarkDeals deals;

	// Preserve the original warm-up sequence
	deals.warmupDeal = generateDeal(generator);

	// Generate all batches from the same random number sequence
	for (auto &batch : deals.batches)
		batch = generateBatch(generator);
	return deals;
}

// Save one row per deal, strain and declarer
void saveReference(std::span<const ddTableResults> tables,
		const std::filesystem::path &path) {
	// Prevent accidental replacement of an existing file
	if (std::filesystem::exists(path))
		throw std::runtime_error("File already exists: " + path.string());
	std::ofstream output(path);
	if (!output)
		throw std::runtime_error("Cannot create " + path.string());
	output << "deal,strain,declarer,tricks" << std::endl;

	for (std::size_t i = 0; i < tables.size(); ++i)
		for (int s = 0; s < DDS_STRAINS; ++s)
			for (int h = 0; h < DDS_HANDS; ++h)
				output << i + 1 << ',' << "SHDCN"[s] << ',' << "NESW"[h] << ','
						<< tables[i].resTable[s][h] << std::endl;

	output.close();
	if (!output)
		throw std::runtime_error("Cannot finish writing " + path.string());
}

// Solve the same set of deals on each trial
TrialResult runTrial(const DDSLibrary &dds,
		const std::array<ddTableDeals, batchesPerTrial> &batches) {
	TrialResult trial;

	for (int b = 0; b < batchesPerTrial; ++b) {
		// Preserve the original deals for subsequent trials
		auto batch = batches[b];
		ddTablesRes results { };

		// Mark every expected result as uncalculated
		for (int i = 0; i < batchSize; ++i)
			for (auto &strain : results.results[i].resTable)
				for (auto &tricks : strain)
					tricks = -1;

		// Measure only the calculation
		const auto start = Clock::now();
		dds.calculateAllTables(batch, results);
		const auto finish = Clock::now();

		trial.elapsed += finish - start;

		// Validate and retain each table
		for (int i = 0; i < batchSize; ++i) {
			const int index = b * batchSize + i;

			for (const auto &strain : results.results[i].resTable)
				for (int tricks : strain) {
					if (tricks < 0 || tricks > 13)
						throw std::runtime_error(
								"Invalid trick count for deal "
										+ std::to_string(index + 1));

					++trial.validCount;
				}

			trial.tables[index] = results.results[i];
		}
	}

	return trial;
}

// Benchmark one DLL and thread count using identical deals
double runBenchmark(const DDSLibrary &dds,
		const std::array<ddTableDeals, batchesPerTrial> &batches,
		const std::filesystem::path &reference) {
	constexpr int trials = 5;

	// Require a positive, odd number of trials
	static_assert(trials > 0 && trials % 2 == 1);
	std::array<double, trials> seconds { };
	for (int i = 0; i < trials; ++i) {
		std::cerr << "Trial " << i + 1 << " of " << trials << std::endl;
		const auto trial = runTrial(dds, batches);

		// Accept a time only after every result matches
		compareResults(trial.tables, reference);
		seconds[i] = trial.elapsed.count();
		if (seconds[i] <= 0)
			throw std::runtime_error("Invalid elapsed time");
		std::cerr << "PASS - " << trial.validCount << " matched, " << seconds[i]
				<< " seconds" << std::endl;
	}

	// Sort the measurements and return the middle value
	std::sort(seconds.begin(), seconds.end());
	return seconds[trials / 2];
}

// Reconfigure DDS and verify one complete trial
double measureThreads(const DDSLibrary &dds, int threads,
		const ddTableDeal &warmupDeal,
		const std::array<ddTableDeals, batchesPerTrial> &batches,
		const std::filesystem::path &reference) {
	dds.setMaxThreads(threads);
	const DDSInfo info = dds.getInfo();
	if (info.noOfThreads != threads)
		throw std::runtime_error(
				"Requested " + std::to_string(threads) + " threads, got "
						+ std::to_string(info.noOfThreads));

	// Warm up after resetting thread memory
	dds.calculateTable(warmupDeal);
	const auto trial = runTrial(dds, batches);
	compareResults(trial.tables, reference);
	if (trial.elapsed.count() <= 0)
		throw std::runtime_error("Invalid elapsed time");
	return trial.elapsed.count();
}

// Timing mode uses the existing generateDeals() and runTrial() functions.
// Keep the original comparison, sweep and reference modes available.
namespace timing {
constexpr std::array<int, 10> counts { 1, 2, 4, 8, 12, 16, 20, 24, 28, 32 };
constexpr std::size_t repeats = 3;
static_assert(repeats > 0 && repeats % 2 == 1);
constexpr std::size_t totalRuns = 2 * seeds.size() * repeats * counts.size();

struct Build {
	const char *name;
	int code;
	std::filesystem::path path;
};

using Samples = std::array<double, repeats>;
using BySeed = std::array<Samples, seeds.size()>;
using ByThreads = std::array<BySeed, counts.size()>;
using Measurements = std::array<ByThreads, 2>;

// A new directory keeps every previous run intact.
std::filesystem::path makeRunDirectory(const std::filesystem::path &root) {
	const auto now = std::chrono::system_clock::now().time_since_epoch();
	const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(now);
	const auto dir = root / ("DDS-timing-" + std::to_string(ms.count()));
	if (!std::filesystem::create_directories(dir))
		throw std::runtime_error(
				"Cannot create a new directory at " + dir.string());
	return dir;
}

std::ofstream openCsv(const std::filesystem::path &path) {
	std::ofstream out(path);
	if (!out)
		throw std::runtime_error("Cannot create " + path.string());
	out.exceptions(std::ios::badbit | std::ios::failbit);
	out << std::fixed << std::setprecision(9);
	return out;
}

// Keep setup, warm-up, validation and file writes outside the solver timer.
double timeTrial(const DDSLibrary &dds, int code, int threads,
		const BenchmarkDeals &deals) {
	dds.setMaxThreads(threads);
	const auto info = dds.getInfo();
	if (info.threading != code || info.noOfThreads != threads)
		throw std::runtime_error(
				"Unexpected threading code or count: "
						+ std::to_string(info.threading) + ", "
						+ std::to_string(info.noOfThreads));

	dds.calculateTable(deals.warmupDeal);
	const auto trial = runTrial(dds, deals.batches);
	if (trial.validCount != dealsPerTrial * DDS_STRAINS * DDS_HANDS)
		throw std::runtime_error("Incomplete trick count");
	if (trial.elapsed.count() <= 0)
		throw std::runtime_error("Invalid elapsed time");
	return trial.elapsed.count();
}

// Take the median separately for each seed, then combine equal-sized datasets.
void writeSummary(const std::filesystem::path &dir,
		const std::array<Build, 2> &builds, const Measurements &data) {
	auto out = openCsv(dir / "summary.csv");
	out << "dll,threading_code,threads";
	for (auto seed : seeds)
		out << ",median_seconds_" << seed;
	out << ",total_median_seconds,deals_per_second,speedup_vs_one_thread"
			<< std::endl;

	for (std::size_t d = 0; d < builds.size(); ++d) {
		double baseline = 0;
		double bestRate = 0;
		int bestCount = 0;

		for (std::size_t c = 0; c < counts.size(); ++c) {
			out << builds[d].name << ',' << builds[d].code << ',' << counts[c];
			double total = 0;
			for (auto samples : data[d][c]) {
				std::sort(samples.begin(), samples.end());
				const double median = samples[repeats / 2];
				out << ',' << median;
				total += median;
			}
			if (counts[c] == 1)
				baseline = total;
			const double rate = (dealsPerTrial * seeds.size()) / total;
			out << ',' << total << ',' << rate << ',' << baseline / total
					<< std::endl;
			if (rate > bestRate) {
				bestRate = rate;
				bestCount = counts[c];
			}
		}
		std::cerr << builds[d].name << " fastest tested: " << bestCount
				<< " threads, " << bestRate << " deals/second" << std::endl;
	}
	out.close();
}

void run(const std::filesystem::path &root,
		const std::filesystem::path &windowsDll,
		const std::filesystem::path &stlDll) {
	const std::array<Build, 2> builds { { { "Windows", 1, windowsDll }, { "STL",
			5, stlDll } } };

	// Check both paths before starting the long run. Load one DLL at a time.
	for (const auto &build : builds) {
		std::cerr << build.name << " " << build.path << std::endl;
		const DDSLibrary dds(build.path.c_str());
		if (dds.getInfo().threading != build.code)
			throw std::runtime_error(
					"Unexpected DLL at " + build.path.string());
	}

	const auto dir = makeRunDirectory(root);
	std::cerr << "Results directory: " << dir << std::endl;
	auto raw = openCsv(dir / "timings.csv");
	raw << "run,dll,threading_code,seed,trial,position,threads,batch_size,"
			"deals,seconds,deals_per_second" << std::endl;

	Measurements data { };
	std::size_t completed = 0;
	std::cerr << std::fixed << std::setprecision(6);

	// Rotate the starting point through all ten positions. The first ten
	// rounds cover every position once. The last five are evenly spaced.
	constexpr std::array<std::size_t, 10> order { 7, 2, 9, 0, 5, 4, 8, 1, 6, 3 };
	for (std::size_t r = 0; r < repeats; ++r) {
		for (std::size_t s = 0; s < seeds.size(); ++s) {
			const auto deals = generateDeals(seeds[s]);
			const auto round = r * seeds.size() + s;
			const auto offset = (2 * s + 3 * r) % counts.size();

			// Alternate which DLL goes first. Give each the same thread order.
			for (std::size_t pass = 0; pass < builds.size(); ++pass) {
				const auto d = (round + pass) % builds.size();
				const auto &build = builds[d];
				const DDSLibrary dds(build.path.c_str());

				for (std::size_t i = 0; i < counts.size(); ++i) {
					const auto c = order[(i + offset) % counts.size()];
					const int threads = counts[c];

					std::cerr << '[' << completed + 1 << '/' << totalRuns
							<< "] " << build.name << " seed " << seeds[s]
							<< " trial " << r + 1 << " threads " << threads
							<< " ... " << std::flush;

					const double seconds = timeTrial(dds, build.code, threads,
							deals);
					data[d][c][s][r] = seconds;
					++completed;
					// Flush each row so a stopped run keeps its completed data.
					raw << completed << ',' << build.name << ',' << build.code
							<< ',' << seeds[s] << ',' << r + 1 << ',' << i + 1
							<< ',' << threads << ',' << batchSize << ','
							<< dealsPerTrial << ',' << seconds << ','
							<< dealsPerTrial / seconds << std::endl;
					std::cerr << seconds << " seconds" << std::endl;
				}
			}
		}
	}
	raw.close();
	writeSummary(dir, builds, data);
	std::cerr << "Completed " << completed << " trials in " << dir << std::endl;
}
}

// Compare batch sizes without changing the existing thread-count benchmark.
// All deals come from generateDeals(). The original storage layout stays intact.
namespace batchTiming
{
    constexpr int threads = 32;
    constexpr std::array<int, 5> sizes{8, 16, 20, 32, 40};
    constexpr std::size_t repeats = 3;
    constexpr std::size_t totalRuns = 2 * seeds.size() * repeats * sizes.size();

    static_assert(batchSize * batchesPerTrial == dealsPerTrial);
    static_assert(repeats > 0 && repeats % 2 == 1);
    static_assert(seeds.size() == sizes.size());
    static_assert([] {
        for (int n : sizes)
            if (n <= 0 || n > MAXNOOFTABLES || dealsPerTrial % n != 0)
                return false;
        return true;
    }(), "Every batch must fit DDS and divide the deal count exactly");

    using Tables = std::array<ddTableResults, dealsPerTrial>;
    using Samples = std::array<double, repeats>;
    using PerSeed = std::array<Samples, seeds.size()>;
    using PerSize = std::array<PerSeed, sizes.size()>;
    using Measurements = std::array<PerSize, 2>;

    struct Trial
    {
        double seconds = 0;
        std::array<double, dealsPerTrial> calls{};
    };

    // The first measured run for each seed supplies the comparison tables.
    // Check later runs across sizes, repetitions and DLLs without extra solves.
    void checkTable(const ddTableResults& table, ddTableResults& saved,
                    bool first, int index)
    {
        for (int s = 0; s < DDS_STRAINS; ++s)
            for (int h = 0; h < DDS_HANDS; ++h)
            {
                const int value = table.resTable[s][h];
                if (value < 0 || value > 13 || (!first && value != saved.resTable[s][h]))
                {
                    std::ostringstream error;
                    error << "Deal " << index + 1 << ", strain " << "SHDCN"[s]
                          << ", declarer " << "NESW"[h] << ", got " << value;
                    if (!first)
                        error << ", expected " << saved.resTable[s][h];
                    throw std::runtime_error(error.str());
                }
            }
        if (first)
            saved = table;
    }

    Trial measure(const DDSLibrary& dds, int code, const BenchmarkDeals& deals,
                  int n, Tables& saved, bool first)
    {
        // Match the previous thread benchmark's setup and untimed warm-up.
        dds.setMaxThreads(threads);
        const auto info = dds.getInfo();
        if (info.threading != code || info.noOfThreads != threads)
            throw std::runtime_error("Unexpected DDS threading code or thread count");
        dds.calculateTable(deals.warmupDeal);

        Trial trial;
        for (int offset = 0; offset < dealsPerTrial; offset += n)
        {
            ddTableDeals input{};
            input.noOfTables = n;
            ddTablesRes output{};

            // Translate the global deal number back into the original 32-deal
            // storage. A 40-deal call, for example, crosses a storage boundary.
            for (int i = 0; i < n; ++i)
            {
                const int index = offset + i;
                input.deals[i] = deals.batches[index / batchSize].deals[index % batchSize];
                for (auto& strain : output.results[i].resTable)
                    for (auto& tricks : strain)
                        tricks = -1;
            }

            const auto start = Clock::now();
            dds.calculateAllTables(input, output);
            const auto finish = Clock::now();

            const double seconds = std::chrono::duration<double>(finish - start).count();
            if (seconds <= 0)
                throw std::runtime_error("Invalid call duration");
            trial.calls[offset / n] = seconds;
            trial.seconds += seconds;

            for (int i = 0; i < n; ++i)
                checkTable(output.results[i], saved[offset + i], first, offset + i);
        }
        return trial;
    }

    void summarise(const std::filesystem::path& directory,
                   const std::array<timing::Build, 2>& builds, const Measurements& times)
    {
        auto file = timing::openCsv(directory / "summary.csv");
        file << "dll,threads,batch_size,calls_per_trial";
        for (auto seed : seeds)
            file << ",median_seconds_" << seed;
        file << ",total_median_seconds,deals_per_second,throughput_change_pct_vs_32"
             << std::endl;

        for (std::size_t d = 0; d < builds.size(); ++d)
        {
            std::array<double, sizes.size()> totals{};
            std::array<std::array<double, seeds.size()>, sizes.size()> medians{};
            double baseline = 0;
            for (std::size_t b = 0; b < sizes.size(); ++b)
            {
                for (std::size_t s = 0; s < seeds.size(); ++s)
                {
                    auto values = times[d][b][s];
                    std::sort(values.begin(), values.end());
                    medians[b][s] = values[repeats / 2];
                    totals[b] += medians[b][s];
                }
                if (sizes[b] == 32)
                    baseline = totals[b];
            }

            std::size_t best = 0;
            for (std::size_t b = 0; b < sizes.size(); ++b)
            {
                const double rate = dealsPerTrial * seeds.size() / totals[b];
                const double change = 100 * (baseline / totals[b] - 1);
                file << builds[d].name << ',' << threads << ',' << sizes[b]
                     << ',' << dealsPerTrial / sizes[b];
                for (double median : medians[b])
                    file << ',' << median;
                file << ',' << totals[b] << ',' << rate << ',' << change << std::endl;
                if (totals[b] < totals[best])
                    best = b;
            }
            std::cerr << builds[d].name << " fastest tested batch: " << sizes[best]
                      << " deals, " << dealsPerTrial * seeds.size() / totals[best]
                      << " deals/second" << std::endl;
        }
        file.close();
    }

    void run(const std::filesystem::path& root, const std::filesystem::path& windowsDll,
             const std::filesystem::path& stlDll)
    {
        const std::array<timing::Build, 2> builds{{
            {"Windows", 1, windowsDll}, {"STL", 5, stlDll}
        }};

        for (const auto& build : builds)
        {
            std::cerr << build.name << " " << build.path << std::endl;
            const DDSLibrary dds(build.path.c_str());
            if (dds.getInfo().threading != build.code)
                throw std::runtime_error("Unexpected DLL at " + build.path.string());
        }

        // Keep the thread-count experiment and all earlier batch runs intact.
        const auto dir = timing::makeRunDirectory(root / "DDS-batches");
        std::cerr << "Results directory: " << dir << std::endl;
        auto raw = timing::openCsv(dir / "timings.csv");
        auto calls = timing::openCsv(dir / "calls.csv");
        raw << "run,dll,threading_code,seed,trial,position,threads,batch_size,"
               "deals,calls,seconds,deals_per_second" << std::endl;
        calls << "run,dll,seed,trial,threads,batch_size,call,first_deal,last_deal,seconds"
              << std::endl;

        Measurements times{};
        std::array<Tables, seeds.size()> saved{};
        std::size_t completed = 0;
        std::cerr << std::fixed << std::setprecision(6);

        // Across five seeds each size appears once at every position per repeat.
        // Alternate which DLL runs first and give both the same size order.
        constexpr std::array<std::size_t, 5> order{3, 0, 4, 1, 2};
        for (std::size_t r = 0; r < repeats; ++r)
        {
            for (std::size_t s = 0; s < seeds.size(); ++s)
            {
                const auto deals = generateDeals(seeds[s]);
                const auto round = r * seeds.size() + s;
                for (std::size_t pass = 0; pass < builds.size(); ++pass)
                {
                    const auto d = (round + pass) % builds.size();
                    const auto& build = builds[d];
                    const DDSLibrary dds(build.path.c_str());

                    for (std::size_t i = 0; i < sizes.size(); ++i)
                    {
                        const auto b = order[(i + s + 2 * r) % sizes.size()];
                        const int n = sizes[b];
                        const int numberOfCalls = dealsPerTrial / n;
                        const bool first = r == 0 && pass == 0 && i == 0;
                        std::cerr << '[' << completed + 1 << '/' << totalRuns << "] "
                                  << build.name << " seed " << seeds[s] << " trial "
                                  << r + 1 << " threads " << threads << " batch "
                                  << n << " ... " << std::flush;

                        const auto trial = measure(dds, build.code, deals, n, saved[s], first);
                        times[d][b][s][r] = trial.seconds;
                        ++completed;

                        // Save per-call timings after the trial for slow-batch analysis.
                        for (int k = 0; k < numberOfCalls; ++k)
                            calls << completed << ',' << build.name << ',' << seeds[s]
                                  << ',' << r + 1 << ',' << threads << ',' << n << ','
                                  << k + 1 << ',' << k * n + 1 << ',' << (k + 1) * n
                                  << ',' << trial.calls[k] << std::endl;
                        raw << completed << ',' << build.name << ',' << build.code
                            << ',' << seeds[s] << ',' << r + 1 << ',' << i + 1 << ','
                            << threads << ',' << n << ',' << dealsPerTrial << ','
                            << numberOfCalls << ',' << trial.seconds << ','
                            << dealsPerTrial / trial.seconds << std::endl;
                        std::cerr << trial.seconds << " seconds" << std::endl;
                    }
                }
            }
        }
        raw.close();
        calls.close();
        summarise(dir, builds, times);
        std::cerr << "Completed " << completed << " trials in " << dir << std::endl;
    }
}

// One-thread diagnostic for a small range of deals from the benchmark.
// Deal numbers are one-based and exclude the warm-up deal.
namespace dealProbe
{
    constexpr const char* labels[] = {"S", "H", "D", "C", "NT"};
    constexpr int repeats = 3;

    void printHands(const ddTableDeal& deal)
    {
        for (int h = 0; h < DDS_HANDS; ++h)
        {
            std::cout << "NESW"[h] << "  ";
            for (int s = 0; s < DDS_SUITS; ++s)
            {
                std::string holding;
                for (int rank = 14; rank >= 2; --rank)
                    if (deal.cards[h][s] & (1u << rank))
                        holding += "23456789TJQKA"[rank - 2];

                std::cout << labels[s] << ' ' << std::left << std::setw(14)
                          << (holding.empty() ? "-" : holding);
            }
            std::cout << std::right << std::endl;
        }
    }

    // Measure a full table (-1) or just one strain (0 to 4).
    // Each filtered call must reproduce the corresponding full-table row.
    double measure(const DDSLibrary& dds, const ddTableDeal& deal,
                   int selected, ddTableResults& reference)
    {
        std::array<double, repeats> times{};
        for (int r = 0; r < repeats; ++r)
        {
            // Reset DDS search memory before the timer, even for repeated deals.
            dds.setMaxThreads(1);
            if (dds.getInfo().noOfThreads != 1)
                throw std::runtime_error("DDS did not configure one thread");

            ddTableDeals input{};
            input.noOfTables = 1;
            input.deals[0] = deal;
            ddTablesRes output{};
            for (auto& row : output.results[0].resTable)
                for (auto& score : row)
                    score = -1;

            const auto start = Clock::now();
            dds.calculateAllTables(input, output, selected);
            const auto finish = Clock::now();
            times[r] = std::chrono::duration<double, std::milli>(finish - start).count();

            for (int s = 0; s < DDS_STRAINS; ++s)
            {
                if (selected >= 0 && selected != s)
                    continue;

                for (int h = 0; h < DDS_HANDS; ++h)
                {
                    const int tricks = output.results[0].resTable[s][h];
                    if (tricks < 0 || tricks > 13)
                        throw std::runtime_error("Missing or invalid trick count");
                    if (selected == -1 && r == 0)
                        reference.resTable[s][h] = tricks;
                    else if (tricks != reference.resTable[s][h])
                        throw std::runtime_error("Trick counts disagree for "
                                                 + std::string(labels[s]) + " "
                                                 + "NESW"[h]);
                }
            }
        }
        std::sort(times.begin(), times.end());
        return times[repeats / 2];
    }

    void run(const std::filesystem::path& dllPath)
    {
        constexpr unsigned seed = 20261220u;
        constexpr int first = 261;
        constexpr int last = 264;
        static_assert(first >= 1 && first <= last && last <= dealsPerTrial);

        const DDSLibrary dds(dllPath.c_str());
        const auto deals = generateDeals(seed);
        dds.setMaxThreads(1);
        dds.calculateTable(deals.warmupDeal);

        std::cout << "DLL " << dllPath << ", threading code " << dds.getInfo().threading
                  << ", seed " << seed << ", one thread, median of " << repeats
                  << std::endl << std::fixed << std::setprecision(3);

        int slowDeal = first;
        int slowStrain = 0;
        double slowTableMs = 0;
        double slowStrainMs = 0;

        for (int number = first; number <= last; ++number)
        {
            const int index = number - 1;
            const auto& deal = deals.batches[index / batchSize].deals[index % batchSize];

            std::cout << std::endl << "Deal " << number << std::endl;
            printHands(deal);

            ddTableResults reference{};
            const double fullMs = measure(dds, deal, -1, reference);
            std::cout << "Full table: " << fullMs << " ms" << std::endl;
            std::cout << "Strain   N   E   S   W      Median ms" << std::endl;

            int longest = 0;
            double longestMs = 0;
            for (int s = 0; s < DDS_STRAINS; ++s)
            {
                const double ms = measure(dds, deal, s, reference);
                std::cout << std::setw(6) << labels[s];
                for (int tricks : reference.resTable[s])
                    std::cout << std::setw(4) << tricks;
                std::cout << std::setw(15) << ms << std::endl;
                if (ms > longestMs)
                {
                    longest = s;
                    longestMs = ms;
                }
            }
            if (fullMs > slowTableMs)
            {
                slowTableMs = fullMs;
                slowDeal = number;
                slowStrain = longest;
                slowStrainMs = longestMs;
            }
        }

        std::cout << std::endl << "Slowest deal: " << slowDeal << " ("
                  << slowTableMs << " ms)" << std::endl
                  << "Slowest strain on that deal: " << labels[slowStrain]
                  << " (" << slowStrainMs << " ms)" << std::endl
                  << "PASS - All filtered trick counts matched the full tables."
                  << std::endl;
    }
}

int main(int argc, char *argv[])
try {
    if (argc > 1 && std::string(argv[1]) == "inspect")
    {
        if (argc != 3)
            throw std::invalid_argument("Expected inspect <dll-path>");
        dealProbe::run(argv[2]);
        return 0;
    }


    if (argc > 1 && std::string(argv[1]) == "batch")
    {
        if (argc != 5)
            throw std::invalid_argument("Expected batch <output-root> <windows-dll> <stl-dll>");
        batchTiming::run(argv[2], argv[3], argv[4]);
        return 0;
    }


	// Eclipse arguments: timing, output root, Windows DLL, STL DLL.
	if (argc > 1 && std::string(argv[1]) == "timing") {
		if (argc != 5)
			throw std::invalid_argument(
					"Expected timing <output-root> <windows-dll> <stl-dll>");
		timing::run(argv[2], argv[3], argv[4]);
		return 0;
	}

	// Specify the DDS library to examine
	const std::filesystem::path dllPath =
			argc > 1 ? argv[1] : "D:/git/DDS/lib/dds.dll";

	// Load the library and its configuration
	const DDSLibrary dds(dllPath.c_str());

	// Allow an optional thread count to be specified
	const bool sweep = argc == 4 && std::string(argv[3]) == "sweep";
	int requestedThreads = 0;
	if (argc > 3 && !sweep) {
		std::istringstream argument(argv[3]);
		if (!(argument >> requestedThreads) || !argument.eof()
				|| requestedThreads < 1) {
			throw std::invalid_argument("Invalid thread count");
		}
		dds.setMaxThreads(requestedThreads);
	}

	// Retrieve the actual DDS configuration
	const DDSInfo info = dds.getInfo();

	// Ensure DDS honoured the requested thread count
	if (requestedThreads > 0 && info.noOfThreads != requestedThreads) {
		throw std::runtime_error(
				"DDS did not configure the requested thread count");
	}

	// Keep standard output in the archived format
	std::cerr << "DLL: " << dllPath << std::endl;
	std::cerr << "Threading code: " << info.threading << std::endl;
	std::cerr << "Configured threads: " << info.noOfThreads << std::endl;

	// Select the original benchmark seed
	const unsigned seed = seeds.front();

	std::cerr << "Seed: " << seed << std::endl;

	// Generate the complete benchmark dataset
	const auto [warmupDeal, batches] = generateDeals(seed);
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

	std::cerr << "Batches generated: " << batchesPerTrial << std::endl;
	std::cerr << "Deals generated: " << dealsPerTrial << std::endl;

	// Automatically test different thread counts
	if (sweep) {
		// Test both thread counts in each order
		constexpr std::array<int, 4> order { 16, 32, 32, 16 };
		std::cerr << std::fixed << std::setprecision(6);
		for (int threads : order) {
			const double seconds = measureThreads(dds, threads, warmupDeal,
					batches, argv[2]);
			std::cerr << threads << " threads: " << seconds << " seconds, PASS"
					<< std::endl;
		}
		return 0;
	}

	// Run repeated trials when comparing against a reference
	if (argc == 3 || argc == 4) {
		std::cerr << std::fixed << std::setprecision(6);
		const double median = runBenchmark(dds, batches, argv[2]);
		std::cerr << "Median seconds: " << median << std::endl;
		std::cerr << "Deals per second: " << dealsPerTrial / median
				<< std::endl;
		return 0;
	}

	// Perform one complete benchmark trial
	const auto [trialResults, elapsed, count] = runTrial(dds, batches);

	// Compare calculated results against the supplied reference
	if (argc > 2) {
		std::span<const ddTableResults> tables { trialResults };

		// When generating a new reference, check the original batch
		if (argc == 5)
			tables = tables.first(batchSize);
		compareResults(tables, argv[2]);
		const auto checked = tables.size() * DDS_STRAINS * DDS_HANDS;
		std::cerr << "PASS - All " << checked
				<< " trick counts match the reference." << std::endl;
	}

	// An optional fourth argument requests a new reference file
	if (argc == 5) {
		// Only generate references using the single-threaded DLL
		if (info.threading != 0 || info.noOfThreads != 1)
			throw std::runtime_error("Use the single-threaded reference DLL");

		// Save and independently read back the results
		saveReference(trialResults, argv[4]);
		compareResults(trialResults, argv[4]);
		std::cerr << "PASS - Saved and read back " << count << " trick counts."
				<< std::endl;
	}

	// Report performance after successful validation
	std::cerr << "Valid trick counts: " << count << std::endl;
	std::cerr << std::fixed << std::setprecision(6);
	std::cerr << "Elapsed time: " << elapsed.count() << " seconds" << std::endl;
	std::cerr << "Deals per second: " << dealsPerTrial / elapsed.count()
			<< std::endl;

	return 0;
}
catch (const std::exception &error) {
	std::cerr << error.what() << std::endl;
	return 1;
}
