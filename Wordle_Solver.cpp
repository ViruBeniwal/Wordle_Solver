#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <utility> // For std::pair
#include <cmath>   // For log2
#include <map>
#include <set>
#include <algorithm>

using namespace std;

// This program finds the best starting word for Wordle by simulating games.
// It uses an information theory approach, where the "best" guess is the one
// that provides the most information, measured by a concept called entropy.

// Feedback Encoding:
// '0' = Green (correct letter, correct position)
// '1' = Yellow (correct letter, wrong position)
// '2' = Gray (letter not in the word)

// --- Global Variables ---

// Stores the complete list of valid Wordle words from the text file.
vector<string> wordList;

// Stores all 243 possible feedback patterns (e.g., "00000", "21021").
vector<string> allFeedbackPatterns;

// --- Memoization (Caching) Maps to Speed Up Computation ---

// Caches the results of filtering the word list to avoid re-computation.
// Key: {guess, feedback, currentWordList}, Value: filteredWordList
map<vector<vector<string>>, vector<string>> filteredListCache;
map<vector<vector<string>>, int> isFilterListCalculated;

// Caches the best guess for a given list of possible words.
// Key: list of possible words, Value: the best word to guess next.
map<vector<string>, string> bestGuessCache;
map<vector<string>, int> isBestGuessCalculated;


// --- Function Definitions ---

// Loads words from "valid-wordle-words.txt" into the provided vector.
void loadWordList(vector<string>& v) {
    string word;
    ifstream inputFile("valid-wordle-words.txt");
    while (getline(inputFile, word)) {
        v.push_back(word);
    }
    inputFile.close();
}

// Converts an integer to its 5-digit base-3 representation.
// This is used to generate every possible feedback pattern, since each of the
// 5 positions can have one of 3 states (0, 1, or 2).
string convertToBase3(int n) {
    string s;
    while (n > 0) {
        s += to_string(n % 3);
        n /= 3;
    }
    while (s.size() < 5) {
        s += '0';
    }
    reverse(s.begin(), s.end());
    return s;
}

// Generates all 3^5 = 243 possible feedback patterns and stores them globally.
void generateAllFeedbackPatterns() {
    for (int i = 0; i < 243; i++) {
        allFeedbackPatterns.push_back(convertToBase3(i));
    }
}

// Checks if a 'candidateWord' is still possible given a 'guess' and its resulting 'feedback'.
bool isPossibleRemainingWord(string candidateWord, string guess, string feedback) {
    // Check for Green matches ('0'). The candidate word MUST have the same letter at that position.
    for (int i = 0; i < 5; i++) {
        if (feedback[i] == '0' && candidateWord[i] != guess[i]) {
            return false;
        }
    }

    // A 'marked' array to handle duplicate letters correctly.
    int marked[5] = {0};

    // Check for Yellow matches ('1'). The candidate MUST contain the letter, but NOT in the same position.
    for (int i = 0; i < 5; i++) {
        if (feedback[i] == '1') {
            bool foundYellowMatch = false;
            for (int k = 0; k < 5; k++) {
                // The letter must exist elsewhere, not be in the same spot, and not already account for a green/yellow.
                if (guess[i] == candidateWord[k] && i != k && feedback[k] != '0' && marked[k] != 1) {
                    foundYellowMatch = true;
                    marked[k] = 1; // Mark this letter in the candidate as used.
                    break;
                }
            }
            if (!foundYellowMatch) {
                return false;
            }
        }
    }
    
    // Check for Gray letters ('2'). The candidate MUST NOT contain this letter anywhere
    // (unless it was already accounted for by a green or yellow match).
    for (int i = 0; i < 5; i++) {
        if (feedback[i] == '2') {
            for (int k = 0; k < 5; k++) {
                if (candidateWord[k] == guess[i] && marked[k] != 1 && feedback[k] != '0') {
                    return false;
                }
            }
        }
    }

    return true;
}

// NOTE: This function is defined but not used in the main simulation.
// It checks if a string contains only unique characters.
bool containsUniqueChars(string s) {
    set<char> charSet;
    for (int i = 0; i < 5; i++) {
        charSet.insert(s[i]);
    }
    return (s.size() == charSet.size());
}

// Simulates the Wordle feedback for a given guess against a secret word.
string calculateFeedback(string secretWord, string guess) {
    string feedback = "*****"; // Initial placeholder
    int marked[5] = {0};

    // 1. Find all Green matches ('0') first.
    for (int i = 0; i < 5; i++) {
        if (secretWord[i] == guess[i]) {
            feedback[i] = '0';
            marked[i] = 1; // Mark this letter in the secret word as used.
        }
    }

    // 2. Find Yellow matches ('1').
    for (int i = 0; i < 5; i++) {
        if (feedback[i] == '*') { // If not already a green match
            for (int j = 0; j < 5; j++) {
                // If letter exists, is not in the same spot, and hasn't been used for another match.
                if (guess[i] == secretWord[j] && marked[j] != 1 && i != j && feedback[j] != '0') {
                    feedback[i] = '1';
                    marked[j] = 1; // Mark this letter in the secret word as used.
                    break;
                }
            }
        }
    }
    
    // 3. Any remaining letters are Gray ('2').
    for (int i = 0; i < 5; i++) {
        if (feedback[i] == '*') {
            feedback[i] = '2';
        }
    }
    return feedback;
}

// This is the core of the solver. It finds the best word to guess next
// from a list of possible words by calculating the entropy for each potential guess.
string findBestGuessByEntropy(vector<string> possibleWordList) {
    // Use cache if this calculation has been done before.
    if (isBestGuessCalculated[possibleWordList] == 1) {
        return bestGuessCache[possibleWordList];
    }
    isBestGuessCalculated[possibleWordList] = 1;

    double maxEntropy = 0.0;
    string bestGuess = possibleWordList[0]; // Default to the first word

    // Iterate through each word in the list as a potential guess.
    for (const auto& guess : possibleWordList) {
        map<string, int> patternCounts;
        // For each potential guess, see how it would filter the current list.
        for (const auto& possibleAnswer : possibleWordList) {
            string feedback = calculateFeedback(possibleAnswer, guess);
            patternCounts[feedback]++;
        }

        // Calculate the entropy for this guess.
        // Entropy = sum of (-p * log2(p)) for each possible outcome.
        // A higher entropy means the guess, on average, splits the remaining
        // word list into smaller, more manageable chunks.
        double currentEntropy = 0.0;
        for (const auto& pair : patternCounts) {
            double probability = (double)pair.second / (double)possibleWordList.size();
            if (probability > 0) {
                currentEntropy += (-probability * log2(probability));
            }
        }
        
        // Update the best guess if the current one has higher entropy.
        if (currentEntropy >= maxEntropy) {
            maxEntropy = currentEntropy;
            bestGuess = guess;
        }
    }

    // Cache and return the result.
    return bestGuessCache[possibleWordList] = bestGuess;
}


int main() {
    loadWordList(wordList);
    generateAllFeedbackPatterns();
    
    vector<string> currentPossibleWords = wordList;
    string bestStartingWord = "default";
    double minAverageMoves = 7.0; // Initialize with a high number

    // --- Main Simulation Loop ---
    // This program finds the best starting word by testing many candidates.
    // For each candidate starting word...
    for (int i = 0; i < wordList.size(); i++) {
        string startingWord = wordList[i];
        long long totalMovesForThisStartWord = 0;

        // ...it simulates a game against every possible secret word.
        for (int j = 0; j < wordList.size(); j++) {
            string secretWord = wordList[j];
            currentPossibleWords = wordList;
            string currentGuess = startingWord;
            int moveCount = 0;
            string feedback;

            // This is the simulation of a single Wordle game.
            do {
                moveCount++;
                feedback = calculateFeedback(secretWord, currentGuess);
                
                if (feedback == "00000") break;

                // Filter the list of possible words based on the feedback.
                vector<string> nextPossibleWords;
                for (const auto& candidate : currentPossibleWords) {
                    if (isPossibleRemainingWord(candidate, currentGuess, feedback)) {
                        nextPossibleWords.push_back(candidate);
                    }
                }
                currentPossibleWords = nextPossibleWords;

                // If the list is empty, there's a logic error.
                if (currentPossibleWords.empty()) {
                    cout << "Error: Word list became empty. Problem with word: " << secretWord << " and guess " << currentGuess << endl;
                    return 1;
                }

                // Find the next best guess using the entropy strategy.
                currentGuess = findBestGuessByEntropy(currentPossibleWords);

            } while (feedback != "00000");
            
            totalMovesForThisStartWord += moveCount;
        }

        // Calculate and report the average score for the tested starting word.
        double averageMoves = (double)totalMovesForThisStartWord / (double)wordList.size();
        cout <<i<< " Average moves for starting word '" << startingWord << "': " << averageMoves << endl;

        if (averageMoves < minAverageMoves) {
            minAverageMoves = averageMoves;
            bestStartingWord = startingWord;
            cout << ">>> New best starting word found: " << bestStartingWord << " with an average of " << minAverageMoves << " moves. <<<" << endl;
        }
    }
    
    cout << "\n--- Simulation Complete ---" << endl;
    cout << "The best starting word is: " << bestStartingWord << endl;
    cout << "It solves Wordle in an average of " << minAverageMoves << " moves." << endl;
    
    return 0;
}