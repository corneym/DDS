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
#include <iostream>
#include <numeric>
#include <random>

#include "../include/dll.h"

constexpr unsigned baselineSeed = 20261218u;
constexpr int batchSize = 32;

// Generate a random deal in DDS binary format
ddTableDeal generateDeal(std::mt19937& generator)
{

	// create a deck
	std::array<unsigned, 52> deck{};
	std::iota(deck.begin(), deck.end(), 0u);

	// shuffle
	std::shuffle(deck.begin(), deck.end(), generator);

	// initialise all sixteen suit holdings to zero
	ddTableDeal deal{};

	for (unsigned i = 0; i < deck.size(); ++i)
	{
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

int main()
{
	// initialise random number generator
	std::mt19937 generator(baselineSeed);

	// discard a warm-up deal
	generateDeal(generator);

	// prepare a collection of deals
	ddTableDeals batch{};
	batch.noOfTables = batchSize;
	for (int i = 0; i < batch.noOfTables; ++i)
	{
		batch.deals[i] = generateDeal(generator);
		// deals.csv format
		// hand order:  North, East, South, West
		std::cout << i + 1;
		for (const auto& hand : batch.deals[i].cards)
			for (unsigned holding : hand)
				std::cout << ',' << holding;
		std::cout << std::endl;
	}

	return 0;
}
