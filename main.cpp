#include <iostream>
#include <algorithm>
#include <vector>
#include <cctype>
#include <sstream>
#include <deque>
#include <set>
#include <unordered_map>
#include <unordered_set>
#include <chrono>
#include <utility>
#include <fstream>
#include <string>
#include "utilityPacker.h"

using namespace std;

class Book {
    private:
        int id;
        string title;
        string author;
        bool isBorrowed;

    public:
        Book() : id(0), title(""), author(""), isBorrowed(false) {}

        Book(int id, string title, string author, bool isBorrowed = false){
            this->id = id;
            this->title = title;
            this->author = author;
            this->isBorrowed = isBorrowed;
        }

        int getId() const {
            return id;
        }

        const string& getTitle() const {
            return title;
        }

        const string& getAuthor() const {
            return author;
        }

        bool getIsBorrowed() const {
            return isBorrowed;
        }

        void setIsBorrowed(bool b) {
            isBorrowed = b;
        }

        string serialize() const {
            return to_string(id) + "|" + storageSanitizerFunc(title) + "|" + storageSanitizerFunc(author) + "|" + (isBorrowed ? "1" : "0");
        }

        static bool deserialize(const string& str, Book& book) {
            auto parts = splitStringFunc(str, '|');
            if(parts.size() != 4) return false;

            int id = stoi(parts[0]);
            string title = parts[1];
            string author = parts[2];
            bool b = (parts[3] == "1");
            book = Book(id, title, author, b);
            return true;
        }
 };

 class Member {
    private:
        int id;
        string name;
        unordered_set<int> borrowedBooks;

    public:
        Member() : id(0), name("") {}

        Member(int id, string name){
            this->id = id;
            this->name = name;
        }

        int getId() const {
            return id;
        }

        const string& getName() const {
            return name;
        }

        const unordered_set<int>& getBorrowedBooks() const {
            return borrowedBooks;
        }

        void addBorrowedBook(int bookId) {
            borrowedBooks.insert(bookId);
        }

        void removeBorrowedBook(int bookId) {
            borrowedBooks.erase(bookId);
        }

        bool hasBorrowedBooks(int bookId) const {
            return borrowedBooks.count(bookId) != 0;
        }

        string serialize() const {
            string temp;
            bool first = true;
            for(int bookId : borrowedBooks) {
                if(!first){
                    temp += ",";
                }
                first = false;
                temp += to_string(bookId);
            }
            return to_string(id) + "|" + storageSanitizerFunc(name) + "|" + temp;
        }

        static bool deserialize(const string& str, Member& member){
            auto parts = splitStringFunc(str, '|');
            if(parts.size() != 3) return false;
            int id = stoi(parts[0]);
            string name = parts[1];
            Member m(id, name);
            if(!parts[2].empty()) {
                auto tempParts = splitStringFunc(parts[2], ',');
                for(auto& bookIdStr : tempParts){
                    if(!bookIdStr.empty()) {
                        m.addBorrowedBook(stoi(bookIdStr));
                    }
                }
            }
            member = std::move(m);
            return true;
        }
 };

 enum class transactionType { BORROW, RETURN };

 struct Transaction {
    int id;
    int bookId;
    int memberId;
    long long timestamp;

    transactionType type;
    
    static string typeToStr(transactionType type) {
        return type == transactionType::BORROW ? "BORROW" : "RETURN";
    }
 };

 struct TrieNode {
    unordered_map<char, TrieNode*> children;
    unordered_set<int> booksIds;
    ~TrieNode() {
        for(auto& child : children){
            delete child.second;
        }
    }
 };

 class Trie {
    private:
        TrieNode* root;
        static inline string normalise(const string& str) {
            return toLowerFunc(trimStringFunc(str));
        }

    public:
        Trie() : root(new TrieNode) {}
        ~Trie() {
            delete root;
        }

        void insert(const string& key, int bookId) {
            string k = normalise(key);
            TrieNode* current = root;
            for(char ch : k) {
                if(!current->children.count(ch)) {
                    current->children[ch] = new TrieNode();
                }
                current = current->children[ch];
                current->booksIds.insert(bookId);
            }
        }

        vector<int> searchPrefix(const string& prefix, size_t limit = 50) const {
            string k = normalise(prefix);
            const TrieNode* current = root;
            for(char ch : k) {
                auto it = current->children.find(ch);
                if(it == current->children.end()) {
                    return {};
                }
                current = it->second;
            }
            vector<int> out;
            out.reserve(min(limit, current->booksIds.size()));
            size_t count = 0;
            for(int id : current->booksIds) {
                out.push_back(id);
                if(count >= limit) {
                    break;
                }
            }
            return out;
        }
 };

 class Library {
    private:
        unordered_map<int, Book> booksById;
        unordered_map<int, Member> membersById;


        Trie titleTrie;
        Trie authorTrie;
        set<pair<string, int>> sortedTitles;

        deque<Transaction> transactions;
        int nextTransactionId = 1;
        int nextBookId = 1;
        int nextMemberId = 1;

        void addTransaction(int bookId, int memberId, transactionType type) {
            long long ts = chrono::duration_cast<chrono::seconds>(chrono::system_clock::now().time_since_epoch()).count();
            transactions.push_back(Transaction{nextTransactionId++, bookId, memberId, ts, type});
            if(transactions.size() > 1000) {
                transactions.pop_front();
            }
        }

    public:
        bool save(const string& bookFile, const string& memberFile) const {
            ofstream bookOut(bookFile);
            if(!bookOut) return false;
            for(const auto&[id, book] : booksById) {
                bookOut << book.serialize() << endl;
            }
            bookOut.close();

            ofstream memberOut(memberFile);
            if(!memberOut) return false;
            for(const auto& [id, member] : membersById) {
                memberOut << member.serialize() << endl;
            }
            return true;
        }

        bool load(const string& bookFile, const string& memberFile) {
            booksById.clear();
            membersById.clear();
            sortedTitles.clear();

            ifstream bookIn(bookFile);
            if(bookIn) {
                string str;
                while(getline(bookIn, str)) {
                    if(trimStringFunc(str).empty()) continue;
                    Book book;
                    if(Book :: deserialize(str, book)) {
                        booksById[book.getId()] = book;
                        nextBookId = max(nextBookId, book.getId() + 1);
                    }
                }
                bookIn.close();
            }

            ifstream memberIn(memberFile);
            if(memberIn) {
                string str;
                while(getline(memberIn, str)) {
                    if(trimStringFunc(str).empty()) continue;
                    Member member;
                    if(Member :: deserialize(str, member)) {
                        membersById[member.getId()] = member;
                        nextMemberId = max(nextMemberId, member.getId() + 1);
                    }
                }
                memberIn.close();
            }

            for(const auto& b : booksById) {
                const Book& book = b.second;
                titleTrie.insert(book.getTitle(), book.getId());
                authorTrie.insert(book.getAuthor(), book.getId());
                sortedTitles.insert({toLowerFunc(book.getTitle()), book.getId()});
            }
            return true;
        }

        int addBook(const string& title, const string& author) {
            Book book(nextBookId++, trimStringFunc(title), trimStringFunc(author), false);
            int id = book.getId();
            booksById[id] = book;
            titleTrie.insert(book.getTitle(), id);
            authorTrie.insert(book.getAuthor(), id);
            sortedTitles.insert({toLowerFunc(book.getTitle()), id});
            return id;
        }

        int addMember(const string& name) {
            Member member(nextMemberId++, trimStringFunc(name));
            int id = member.getId();
            membersById[id] = member;
            return id;
        }

        vector<int> searchBookByTitle(const string& title, size_t limit = 20) {
            return titleTrie.searchPrefix(title, limit);
        }

        vector<int> searchBookByAuthor(const string& author, size_t limit = 20) {
            return authorTrie.searchPrefix(author, limit);
        }

        vector<int> listAllSortedBooks() const {
            vector<int> bookIds;
            bookIds.reserve(sortedTitles.size());
            for(auto& [title, id] : sortedTitles) {
                bookIds.push_back(id);
            }
            return bookIds;
        }

        vector<int> listAllBorrowedBooks() const {
            vector<int> borrowedBooksIds;
            for(const auto& [id, book] : booksById){
                if(book.getIsBorrowed()) {
                    borrowedBooksIds.push_back(id);
                }
            }
            sort(borrowedBooksIds.begin(), borrowedBooksIds.end(), [&](int a, int b){
                return toLowerFunc(booksById.at(a).getTitle()) < toLowerFunc(booksById.at(b).getTitle());
            });
            return borrowedBooksIds;
        }

        bool borrowBook(int bookId, int memberId, string& message) {
            auto bookIt = booksById.find(bookId);
            if(bookIt == booksById.end()) {
                message = "Book ID not found.";
                return false;
            }

            auto memberIt = membersById.find(memberId);
            if(memberIt == membersById.end()) {
                message = "Member ID not found.";
                return false;
            }

            if(bookIt->second.getIsBorrowed()) {
                message = "Book is already Borrowed.";
                return false;
            }

            bookIt->second.setIsBorrowed(true);
            memberIt->second.addBorrowedBook(bookId);
            addTransaction(bookId, memberId, transactionType :: BORROW);
            message = "Book borrowed successfully.";
            return true;
        }

        bool returnBook(int bookId, int memberId, string& message) {
            auto bookIt = booksById.find(bookId);
            if(bookIt == booksById.end()) {
                message = "Book ID not found.";
                return false;
            }

            auto memberIt = membersById.find(memberId);
            if(memberIt == membersById.end()) {
                message = "Member ID not found.";
                return false;
            }

            if(!bookIt->second.getIsBorrowed()){
                message = "Book was not borrowed.";
                return false;
            }

            if(!memberIt->second.hasBorrowedBooks(bookId)) {
                message = "This member did not borrow this book.";
                return false;
            }

            bookIt->second.setIsBorrowed(false);
            memberIt->second.removeBorrowedBook(bookId);
            addTransaction(bookId, memberId, transactionType :: RETURN);
            message = "Book returned successfully.";
            return true;
        }

        const Book* getBookById(int bookId) const {
            auto it = booksById.find(bookId);
            if(it != booksById.end()) {
                return &it->second;
            }
            return nullptr;
        }

        const Member* getMemberById(int memberId) const {
            auto it = membersById.find(memberId);
            if(it != membersById.end()) {
                return &it->second;
            }
            return nullptr;
        }

        vector<Transaction> getRecentTransactions(size_t limit = 10) const {
            vector<Transaction> recentTransactions;
            size_t n = transactions.size();
            size_t start = (n > limit) ? n - limit : 0;
            for(size_t i = start; i < n; i++){
                recentTransactions.push_back(transactions[i]);
            }
            return recentTransactions;
        }

        vector<pair<int,string>> allMembers() const {
            vector<pair<int,string>> membersList;
            membersList.reserve(membersById.size());
            for(const auto& p : membersById){
                membersList.push_back({p.first, p.second.getName()});
            }
            sort(membersList.begin(), membersList.end(), [](auto& a, auto& b){
                return a.first < b.first;
            });
            return membersList;
        }
 };

 static void printBookLine(const Book& book) {
    cout << "ID : " << book.getId() << " | \"" << book.getTitle() << "\" by " << book.getAuthor() << (book.getIsBorrowed() ? " [BORROWED]" : " [AVAILABLE]") << "\n";
 }

 static void printTransactionLine(const Transaction& transaction) {
    time_t tt = (time_t) transaction.timestamp;
    string when = string(ctime(&tt));
    if(!when.empty() && when.back() == '\n') when.pop_back();
    cout << "# "<< transaction.id << " " << Transaction::typeToStr(transaction.type) << " bookID: " << transaction.bookId << ", memberID: " << transaction.memberId << " at " << when << "\n";
 }


 static void showMenu() {
    cout << "\n==== Library Management ====\n"
         << "1.  Add Book\n"
         << "2.  Add Member\n"
         << "3.  Search Books by Title Prefix (Autocomplete)\n"
         << "4.  Search Books by Author Prefix (Autocomplete)\n"
         << "5.  Borrow Book\n"
         << "6.  Return Book\n"
         << "7.  Display All Books (Sorted by Title)\n"
         << "8.  Display Borrowed Books\n"
         << "9.  Show Recent Transactions\n"
         << "10. Save & Exit\n"
         << "Choose: ";
 
}


int main() {
    ios::sync_with_stdio(false);
    cin.tie(nullptr);

    Library lib;

    const string BOOKS_FILE = "books.db";
    const string MEMBERS_FILE = "members.db";

    lib.load(BOOKS_FILE, MEMBERS_FILE);

    while(true) {
        showMenu();

        int choice;
        cin >> choice;
        cin.ignore(numeric_limits<streamsize>::max(), '\n');

        if(choice == 1) {
            cout << "Enter book title: ";
            string title;
            getline(cin, title);

            cout << "Enter book author: ";
            string author;
            getline(cin, author);

            int bookID = lib.addBook(title, author);
            cout << "Book has been added to BooksList with ID: " << bookID << "\n";
        }
        else if(choice == 2) {
            cout << "Enter member name: ";
            string name;
            getline(cin, name);

            int memberID = lib.addMember(name);
            cout << "Member has been added to MembersList with ID:  " << memberID << "\n";
        }
        else if(choice == 3) {
            cout << "Enter the title prefix: ";
            string prefix;
            getline(cin, prefix);

            auto id = lib.searchBookByTitle(prefix, 20);
            if(id.empty()) {
                cout << "No Matches found." << endl;
            }
            else {
                cout << "Matches: ";
                for(int i : id){
                    auto book = lib.getBookById(i);
                    if(book){
                        printBookLine(*book);
                    }
                }
            }
        }
        else if(choice == 4) {
            cout << "Enter the author prefix: ";
            string prefix;
            getline(cin, prefix);

            auto id = lib.searchBookByAuthor(prefix, 20);
            if(id.empty()){
                cout << "No Matches found.";
            }
            else {
                cout << "Matches: ";
                for(int i :  id){
                    auto book = lib.getBookById(i);
                    if(book) {
                        printBookLine(*book);
                    }
                }
            }
        }
        else if(choice == 5) {
            cout << "Enter Book ID to borrow: ";
            int bookID;
            cin >> bookID;
            cin.ignore(numeric_limits<streamsize>::max(), '\n');

            cout << "Enter Member ID: ";
            int memberID;
            cin >> memberID;
            cin.ignore(numeric_limits<streamsize>::max(), '\n');

            string message;
            if(lib.borrowBook(bookID, memberID, message)) {
                cout << message << endl;
            }
            else {
                cout << "Failed: " << message << endl;
            }
        }
        else if(choice == 6) {
            cout << "Enter Book ID to return: ";
            int bookID;
            cin >> bookID;
            cin.ignore(numeric_limits<streamsize>::max(), '\n');

            cout << "Enter Member ID: ";
            int memberID;
            cin >> memberID;
            cin.ignore(numeric_limits<streamsize>::max(), '\n');
            
            string message;
            if(lib.returnBook(bookID, memberID, message)) {
                cout << message << endl;
            }
            else {
                cout << "Failed: " << message << endl;
            }
        }
        else if(choice == 7) {
            auto id = lib.listAllSortedBooks();
            if(id.empty()) {
                cout << "No books in library." << endl;
            }
            else {
                cout << "All Books: ";
                for(int i : id) {
                    auto book = lib.getBookById(i);
                    if(book) {
                        printBookLine(*book);
                    }
                } 
            }
        }
        else if(choice  == 8) {
            auto id = lib.listAllBorrowedBooks();
            if(id.empty()) {
                cout << "No borrowed books." << endl;
            }
            else {
                cout << "Borrowed Books: ";
                for(int i : id) {
                    auto book = lib.getBookById(i);
                    if(book) {
                        printBookLine(*book);
                    }
                }
            }
        }
        else if(choice == 9) {
            auto transactions = lib.getRecentTransactions(10);
            if(transactions.empty()) {
                cout << "No recent transactions." << endl;
            }
            else {
                cout << "Recent Transactions: ";
                for(const auto& transaction : transactions) {
                    printTransactionLine(transaction);
                }
            }
        }
        else if(choice == 10) {
            if(lib.save(BOOKS_FILE, MEMBERS_FILE)) {
                cout << "Saved to \"" << BOOKS_FILE << "\" and \"" << MEMBERS_FILE << endl;
            }
            else {
                cout << "Data Saving Failed." << endl;
            }
            break;
        }
        else {
            cout << "Invalid choice. Please try again." << endl;
        }
    }
    return 0;
}