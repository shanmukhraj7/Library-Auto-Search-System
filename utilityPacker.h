#ifndef UTILS_H
# define UTILS_H

#include <vector>
#include <string>
#include <sstream>
#include <cctype>

using namespace std;

static inline string toLowerFunc(string str) {
    for(char& ch : str) ch = (char) tolower((unsigned char) ch);
    return str;
}

static inline string trimStringFunc(const string& str) {
    size_t i = 0;
    size_t j = str.size();

    while(i < j && isspace((unsigned char) str[i])) i++;
    while(i < j && isspace((unsigned char) str[j - 1])) j--;

    return str.substr(i, j - i);
}

static inline string storageSanitizerFunc(string str) {
    for(char& ch : str) {
        if(ch == '|'){
            ch = '/';
        }
    }
    return str;
}

static inline vector<string> splitStringFunc(const string& str, char delimiter) {
    vector<string> parts;
    string part;
    stringstream ss(str);
    while(getline(ss, part, delimiter)){
        parts.push_back(part);
    }
    return parts;
}

#endif