// C++20 or later

// streams
#include <iostream>
#include <fstream>
#include <sstream>
// containers
#include <string>
#include <vector>
#include <map>
#include <unordered_map>
#include <set>
#include <unordered_set>
// other
#include <iterator>
#include <algorithm>
#include <cmath>
#include <ranges>
#include <numeric>

// WORK WITH DOCUMENT
class Document {
private:
    std::string name;
    size_t total_words = 0;
    std::unordered_map<std::string, size_t> words; // word -> occurences
    void update_word(const std::string& word);

public:
    explicit Document (const std::string& filename);

    size_t get_total_words () const { return total_words; };
    size_t get_unique_words () const { return words.size(); };
    std::vector<std::string> get_all_words () const;
    std::vector<std::string> get_top_words (size_t number) const;

    size_t count (const std::string& word) const {
        if (words.find(word) != words.end()) return words.at(word);
        return 0;
    };
};

Document::Document (const std::string& filename) : name(filename) {
    std::ifstream doc (filename);
    if (doc.is_open()) {
        std::stringstream buffer;
        buffer << doc.rdbuf();
        std::string content = buffer.str(); // to read from file once
        
        std::string word;
        std::for_each(content.begin(), content.end(), [&](char ch){
            ch = std::tolower(static_cast<unsigned char> (ch)); 
            if (std::isalnum(ch) || ch == '-' || ch == '\'') {
                word += ch;
            } else if (!word.empty()){
                update_word(word);
                word.clear();
            }
        });
        if (!word.empty()) update_word(word);

    } else {
        throw std::runtime_error("Unable to open file \"" + filename + "\"");
    }
}

void Document::update_word(const std::string& word) {
    if (words.find(word) == words.end()) {
        words[word] = 1;
    } else {
        ++words[word];
    }
    ++total_words;
}

std::vector<std::string> Document::get_all_words () const {
    std::vector<std::string> result;
    result.reserve(get_unique_words());
    std::transform(words.begin(), words.end(), std::back_inserter(result), [](const auto& pair){return pair.first;});
    return result;
}

std::vector<std::string>  Document::get_top_words (size_t number) const {
    if (number == 0 || words.empty()) return {};
    std::vector<std::pair<std::string, size_t>> sorted (words.begin(), words.end());
    if (sorted.size() > number){ 
        std::nth_element(sorted.begin(), sorted.begin() + number, sorted.end(), [](const auto& a, const auto& b){return a.second > b.second;});
        sorted.resize(number);
    }
    // and only the top-N element are sorted
    std::sort(sorted.begin(), sorted.end(), [](const auto& a, const auto&b){
        if (a.second != b.second) return a.second > b.second;
        return a.first < b.first;
    });
    std::vector<std::string> top_words;
    top_words.reserve(number);
    std::transform(sorted.begin(), sorted.end(), std::back_inserter(top_words), [](const auto& pair){return pair.first;});
    return top_words;
}

// ANALYSIS
class Analyzer {
private:
    std::map<std::string, Document> docs;
    std::unordered_map<std::string, std::vector<std::string>> inverted_index;
    mutable std::unordered_map<std::string, double> idf_cache; // mutable to make tf and idf functions const
    void upload_file (const std::string& filename);
    void sort_inverted_index ();
public:
    explicit Analyzer (const std::vector<std::string>& filenames);

    bool has_doc (const std::string& filename) const { return docs.find(filename) != docs.end(); };

    size_t count (const std::string& word, const std::string& filename) const { 
        if (docs.find(filename) != docs.end()) return docs.at(filename).count(word);
        return 0;
    }
    size_t get_total_words (const std::string& filename) const {
        if (docs.find(filename) != docs.end()) return docs.at(filename).get_total_words();
        return 0;
    }
    size_t get_unique_words (const std::string& filename) const {
        if (docs.find(filename) != docs.end()) return docs.at(filename).get_unique_words();
        return 0;
    }
    std::vector<std::string> get_top_words (const std::string& filename, size_t number) const {
        if (docs.find(filename) != docs.end()) return docs.at(filename).get_top_words(number);
        return {};
    }

    size_t get_collection_size () const { return docs.size(); };
    std::vector<std::string> get_docs_with_word (const std::string& word) const;
    std::vector<std::string> get_docs_with_words (const std::vector<std::string>& words) const;

    double tf (const std::string& word, const std::string& filename) const;
    double idf (const std::string& word) const;
};

Analyzer::Analyzer (const std::vector<std::string>& filenames) {
    std::for_each(filenames.begin(), filenames.end(), [&](const std::string& filename){
        upload_file(filename);
    });
    sort_inverted_index();
    std::cout << "\nDocs uploaded: " << docs.size() << "\n\n";
}

void Analyzer::sort_inverted_index () {
    std::for_each(inverted_index.begin(), inverted_index.end(), [](auto& pair){
        std::sort(pair.second.begin(), pair.second.end());
    });
}

void Analyzer::upload_file (const std::string& filename) {
    if (docs.find(filename) != docs.end()) {
        std::cout << "Warning: Duplicate file \"" << filename << "\"\n";
        return;
    }
    try {
        Document doc (filename);
        docs.emplace(filename, std::move(doc)); // class Document supports move semantics
    
        auto all_words = docs.at(filename).get_all_words();
        std::for_each(all_words.begin(), all_words.end(), [&](const std::string& word){
            inverted_index[word].push_back(filename);
        });

        std::cout << "Success: Uploaded \"" << filename << "\"\n";
    } catch (std::exception& e) {
        std::cout << "Error:   " << e.what() << "\n";
    }
}

std::vector<std::string> Analyzer::get_docs_with_word (const std::string& word) const {
    auto it = inverted_index.find(word);
    if (it != inverted_index.end()){
        return it->second;
    }
    return {};
}

std::vector<std::string> Analyzer::get_docs_with_words (const std::vector<std::string>& words) const {
    if (words.empty()) return {};

    auto init_docs = get_docs_with_word(words[0]);
    if (init_docs.empty()) return {};

    std::set<std::string> candidates (init_docs.begin(), init_docs.end());
    std::for_each(words.begin() + 1, words.end(), [&](const std::string& word){
        auto word_docs = get_docs_with_word(word);
        std::set<std::string> word_set (word_docs.begin(), word_docs.end());

        std::set<std::string> intersection;
        std::set_intersection(
            candidates.begin(), candidates.end(),
            word_set.begin(), word_set.end(), std::inserter(intersection, intersection.begin())
        );
        candidates = std::move(intersection);
    });
    std::vector<std::string> result;
    result.reserve(candidates.size());
    std::transform(candidates.begin(), candidates.end(), std::back_inserter(result), [](const std::string& doc){return doc;});
    return result;
}

double Analyzer::tf (const std::string& word, const std::string& filename) const {
    return static_cast<double>(count(word, filename)) / static_cast<double>(get_total_words(filename));
}

double Analyzer::idf (const std::string& word) const {
    if (idf_cache.find(word) != idf_cache.end()) return idf_cache.at(word);
    size_t docs_count = get_docs_with_word(word).size();
    double idf = (docs_count == 0) ? INFINITY : std::log( static_cast<double>(get_collection_size()) / static_cast<double>(docs_count));
    idf_cache.insert({word, idf});
    return idf;
}

// MAIN
std::vector<std::string> split (const std::string& str, char delimiter);
std::string join (const std::vector<std::string>& v, char delimiter);
void process_query (const Analyzer& analyzer);

int main (int argn, char** argv) {
    if (argn != 2) {
        std::cout << "Usage: <program> <documents list>\n";
        return 1;
    }

    std::ifstream doc_list (argv[1]);
    std::vector<std::string> docs;
    
    if (doc_list.is_open()) {
        std::stringstream buffer;
        buffer << doc_list.rdbuf();
        std::string content = buffer.str();
        docs = split(content, '\n');
    } else {
        std::cout << "Unable to open file " << argv[1] << "\n";
        return 1;
    }

    Analyzer analyzer (docs);
    if (analyzer.get_collection_size() != 0) process_query(analyzer);
    
    return 0;
}

std::vector<std::string> split (const std::string& str, char delimiter) {
    std::vector<std::string> splitted;
    std::string buffer;
    
    std::for_each(str.begin(), str.end(), [&](char ch){
        if (ch == delimiter) {
            splitted.push_back(buffer);
            buffer.clear();
        } else {
            buffer += ch;
        }
    });

    if (!buffer.empty()) splitted.push_back(buffer);
    return splitted;
}

std::string join (const std::vector<std::string>& v, char delimiter){
    if (v.empty()) return "";
    std::string joined = v[0];
    std::for_each(v.begin() + 1, v.end(), [&](const std::string& str){
        joined += delimiter + str;
    });
    return joined;
}

void process_query (const Analyzer& analyzer) {
    std::string line;
    std::getline(std::cin, line);
    if (line.empty()) return;

    auto query = split(line, ' ');

    std::string query_type = query[0];

    if (query_type == "WORD") {
        if (query.size() != 2) {
            std::cout << "Usage: WORD <word>\n\n";
        } else {
            std::string word = query[1];
            std::transform(word.begin(), word.end(), word.begin(), [](char ch){return std::tolower(ch);});
            auto docs_with_word = analyzer.get_docs_with_word(word);

            std::cout << "\nWord: "              << word << "\n";
            std::cout << "Documents total: "     << analyzer.get_collection_size() << "\n";
            std::cout << "Documents with word: " << docs_with_word.size() << "\n";
            std::cout << "IDF: "                 << analyzer.idf(word) << "\n";
            
            if (docs_with_word.size() > 0) {
                std::cout << "Appears in:\n";
                std::for_each(docs_with_word.begin(), docs_with_word.end(), [](std::string name){
                    std::cout << "- " << name << "\n";
                });
            }
            std::cout << "\n";
        }

    } else if (query_type == "WORD_IN_DOC") {
        if (query.size() != 3) {
            std::cout << "Usage: WORD_IN_DOC <word> <document>\n\n";
        } else {
            std::string word = query[1];
            std::string doc = query[2];
            std::transform(word.begin(), word.end(), word.begin(), [](char ch){return std::tolower(ch);});
            if (analyzer.has_doc(doc)) {

                double tf = analyzer.tf(word, doc); 
                double idf = analyzer.idf(word);

                std::cout << "\nWord: "   << word << "\n";
                std::cout << "Document: " << doc << "\n";
                std::cout << "Count: "    << analyzer.count(word, doc) << "\n";
                std::cout << "TF: "       << tf << "\n";
                std::cout << "TF-IDF: "   << tf * idf << "\n\n";
            } else {
                std::cout << "Error:   there is no file \"" << doc << "\"\n\n";
            }
        }

    } else if (query_type == "DOC") {
        if (query.size() < 2 || query.size() > 3) {
            std::cout << "Usage: DOC <document>\n\n";
        } else {
            std::string doc = query[1];
            int64_t number = 10;
            if (query.size() == 3) try {
                number = std::stoi(query[2]); 
            } catch (std::exception& e) {
                std::cout << "Error: invalid top words list size\n\n";
                return process_query(analyzer);
            }
            if (number <= 0) {
                std::cout << "Error: invalid top words list size\n\n";
                return process_query(analyzer);
            }

            if (analyzer.has_doc(doc)) {
                auto top_words = analyzer.get_top_words(doc, number);

                std::cout << "\nDocument: "   << doc << "\n";
                std::cout << "Total words: "  << analyzer.get_total_words(doc) << "\n";
                std::cout << "Unique words: " << analyzer.get_unique_words(doc) << "\n";
                std::cout << "Top words:\n";
                size_t i = 1;
                std::for_each(top_words.begin(), top_words.end(), [&](std::string word){
                    std::cout << i << ". " << word << " (" << analyzer.tf(word, doc) << ")\n";
                    ++i;
                });
                std::cout << "\n";
            } else {
                std::cout << "Error:   there is no file \"" << doc << "\"\n\n";
            }
        }
        
    } else if (query_type == "QUERY") {
        std::vector<std::string> words (query.begin() + 1, query.end());
        std::for_each(words.begin(), words.end(), [&](std::string& word){
            std::transform(word.begin(), word.end(), word.begin(), [](char ch){
                return std::tolower(static_cast<unsigned char>(ch));
            });
        });
        std::string exp = join(words, ' ');
        auto docs_with_words = analyzer.get_docs_with_words(words);

        std::cout << "Query: " << exp << "\n";
        std::cout << "Results: \n";
        size_t i = 1;
        std::for_each(docs_with_words.begin(), docs_with_words.end(), [&](std::string doc){
            double sum = std::accumulate(words.begin(), words.end(), 0.0, [&](double total, const std::string& word){
                return total + analyzer.tf(word, doc) * analyzer.idf(word);
            });
            std::cout << i << ". " << doc << " (" << sum << ")\n";
            ++i;
        });
        std::cout << "\n";

    } else {
        std::cout << "Warning: Unknown command \"" << query_type << "\"\n";
        std::cout << "\nAvailable commands:\n";
        std::cout << "\tWORD         <word>\n";
        std::cout << "\tWORD_IN_DOC  <word> <document>\n";
        std::cout << "\tDOC          <document> (N)\n";
        std::cout << "\tQUERY        <word1> <word2> ...\n\n";
    }

    process_query(analyzer);
}