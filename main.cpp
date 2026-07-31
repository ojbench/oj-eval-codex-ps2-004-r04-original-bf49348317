#include <algorithm>
#include <cctype>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <unordered_set>
#include <utility>
#include <vector>

namespace {

using i64 = long long;
namespace fs = std::filesystem;

struct User {
  std::string id;
  std::string password;
  std::string name;
  int privilege = 0;
};

struct Book {
  std::string isbn;
  std::string name;
  std::string author;
  std::string keyword;
  long long price = 0;
  long long stock = 0;
};

struct Session {
  std::string user_id;
  int privilege = 0;
  std::optional<std::string> selected_isbn;
};

struct FinanceRecord {
  long long income = 0;
  long long outcome = 0;
};

std::string trim(const std::string &input) {
  std::size_t left = 0;
  while (left < input.size() && input[left] == ' ') {
    ++left;
  }
  std::size_t right = input.size();
  while (right > left && input[right - 1] == ' ') {
    --right;
  }
  return input.substr(left, right - left);
}

bool is_visible_ascii(char ch) {
  unsigned char value = static_cast<unsigned char>(ch);
  return value >= 33 && value <= 126;
}

bool valid_identifier(const std::string &text, std::size_t max_len) {
  if (text.empty() || text.size() > max_len) {
    return false;
  }
  for (char ch : text) {
    if (!(std::isdigit(static_cast<unsigned char>(ch)) ||
          std::isalpha(static_cast<unsigned char>(ch)) || ch == '_')) {
      return false;
    }
  }
  return true;
}

bool valid_ascii_no_quote(const std::string &text, std::size_t max_len) {
  if (text.empty() || text.size() > max_len) {
    return false;
  }
  for (char ch : text) {
    if (!is_visible_ascii(ch) || ch == '"') {
      return false;
    }
  }
  return true;
}

bool valid_ascii_visible(const std::string &text, std::size_t max_len) {
  if (text.empty() || text.size() > max_len) {
    return false;
  }
  for (char ch : text) {
    if (!is_visible_ascii(ch)) {
      return false;
    }
  }
  return true;
}

std::vector<std::string> split(const std::string &text, char delim) {
  std::vector<std::string> result;
  std::string current;
  std::stringstream ss(text);
  while (std::getline(ss, current, delim)) {
    result.push_back(current);
  }
  if (!text.empty() && text.back() == delim) {
    result.push_back("");
  }
  return result;
}

std::string escape_field(const std::string &text) {
  std::string out;
  out.reserve(text.size());
  for (char ch : text) {
    if (ch == '\\' || ch == '\t' || ch == '\n') {
      out.push_back('\\');
      if (ch == '\\') {
        out.push_back('\\');
      } else if (ch == '\t') {
        out.push_back('t');
      } else {
        out.push_back('n');
      }
    } else {
      out.push_back(ch);
    }
  }
  return out;
}

std::string unescape_field(const std::string &text) {
  std::string out;
  out.reserve(text.size());
  for (std::size_t i = 0; i < text.size(); ++i) {
    if (text[i] == '\\' && i + 1 < text.size()) {
      ++i;
      if (text[i] == 't') {
        out.push_back('\t');
      } else if (text[i] == 'n') {
        out.push_back('\n');
      } else {
        out.push_back(text[i]);
      }
    } else {
      out.push_back(text[i]);
    }
  }
  return out;
}

std::string format_money(long long cents) {
  std::ostringstream out;
  out << (cents / 100) << '.' << std::setw(2) << std::setfill('0')
      << std::llabs(cents % 100);
  return out.str();
}

bool parse_positive_int(const std::string &text, int &value) {
  if (text.empty() || text.size() > 10) {
    return false;
  }
  long long number = 0;
  for (char ch : text) {
    if (!std::isdigit(static_cast<unsigned char>(ch))) {
      return false;
    }
    number = number * 10 + (ch - '0');
    if (number > 2147483647LL) {
      return false;
    }
  }
  if (number <= 0) {
    return false;
  }
  value = static_cast<int>(number);
  return true;
}

bool parse_nonnegative_int(const std::string &text, int &value) {
  if (text.empty() || text.size() > 10) {
    return false;
  }
  long long number = 0;
  for (char ch : text) {
    if (!std::isdigit(static_cast<unsigned char>(ch))) {
      return false;
    }
    number = number * 10 + (ch - '0');
    if (number > 2147483647LL) {
      return false;
    }
  }
  value = static_cast<int>(number);
  return true;
}

bool parse_money_strict(const std::string &text, long long &value, bool positive_only) {
  if (text.empty() || text.size() > 13) {
    return false;
  }
  int dot_count = 0;
  for (char ch : text) {
    if (!(std::isdigit(static_cast<unsigned char>(ch)) || ch == '.')) {
      return false;
    }
    if (ch == '.') {
      ++dot_count;
    }
  }
  if (dot_count > 1) {
    return false;
  }
  std::string integer_part = text;
  std::string frac_part;
  auto pos = text.find('.');
  if (pos != std::string::npos) {
    integer_part = text.substr(0, pos);
    frac_part = text.substr(pos + 1);
    if (frac_part.empty() || frac_part.size() > 2) {
      return false;
    }
  }
  if (integer_part.empty()) {
    return false;
  }
  long long integer_value = 0;
  for (char ch : integer_part) {
    if (!std::isdigit(static_cast<unsigned char>(ch))) {
      return false;
    }
    integer_value = integer_value * 10 + (ch - '0');
    if (integer_value > 100000000000LL) {
      return false;
    }
  }
  long long frac_value = 0;
  if (!frac_part.empty()) {
    if (frac_part.size() == 1) {
      frac_value = (frac_part[0] - '0') * 10;
    } else {
      frac_value = (frac_part[0] - '0') * 10 + (frac_part[1] - '0');
    }
  }
  value = integer_value * 100 + frac_value;
  if (positive_only && value <= 0) {
    return false;
  }
  return true;
}

class Store {
 public:
  Store() { init(); }

  void run() {
    std::string line;
    while (std::getline(std::cin, line)) {
      std::string cleaned = trim(line);
      if (cleaned.empty()) {
        continue;
      }
      if (cleaned == "exit" || cleaned == "quit") {
        break;
      }
      if (!execute(cleaned)) {
        std::cout << "Invalid\n";
      }
    }
  }

 private:
  const fs::path data_dir_ = ".bookstore_data";
  const fs::path users_file_ = data_dir_ / "users.tsv";
  const fs::path books_file_ = data_dir_ / "books.tsv";
  const fs::path finance_file_ = data_dir_ / "finance.tsv";

  std::map<std::string, User> users_;
  std::map<std::string, Book> books_;
  std::vector<FinanceRecord> finances_;
  std::vector<Session> login_stack_;

  void init() {
    fs::create_directories(data_dir_);
    load_users();
    load_books();
    load_finance();
    if (users_.find("root") == users_.end()) {
      User root{"root", "sjtu", "root", 7};
      users_[root.id] = root;
      save_users();
    }
  }

  void load_users() {
    users_.clear();
    std::ifstream in(users_file_);
    std::string line;
    while (std::getline(in, line)) {
      auto fields = split(line, '\t');
      if (fields.size() != 4) {
        continue;
      }
      User user;
      user.id = unescape_field(fields[0]);
      user.password = unescape_field(fields[1]);
      user.name = unescape_field(fields[2]);
      user.privilege = std::stoi(fields[3]);
      users_[user.id] = user;
    }
  }

  void save_users() const {
    std::ofstream out(users_file_, std::ios::trunc);
    for (const auto &[id, user] : users_) {
      out << escape_field(user.id) << '\t' << escape_field(user.password) << '\t'
          << escape_field(user.name) << '\t' << user.privilege << '\n';
    }
  }

  void load_books() {
    books_.clear();
    std::ifstream in(books_file_);
    std::string line;
    while (std::getline(in, line)) {
      auto fields = split(line, '\t');
      if (fields.size() != 6) {
        continue;
      }
      Book book;
      book.isbn = unescape_field(fields[0]);
      book.name = unescape_field(fields[1]);
      book.author = unescape_field(fields[2]);
      book.keyword = unescape_field(fields[3]);
      book.price = std::stoll(fields[4]);
      book.stock = std::stoll(fields[5]);
      books_[book.isbn] = book;
    }
  }

  void save_books() const {
    std::ofstream out(books_file_, std::ios::trunc);
    for (const auto &[isbn, book] : books_) {
      out << escape_field(book.isbn) << '\t' << escape_field(book.name) << '\t'
          << escape_field(book.author) << '\t' << escape_field(book.keyword) << '\t'
          << book.price << '\t' << book.stock << '\n';
    }
  }

  void load_finance() {
    finances_.clear();
    std::ifstream in(finance_file_);
    std::string line;
    while (std::getline(in, line)) {
      auto fields = split(line, '\t');
      if (fields.size() != 2) {
        continue;
      }
      finances_.push_back({std::stoll(fields[0]), std::stoll(fields[1])});
    }
  }

  void save_finance() const {
    std::ofstream out(finance_file_, std::ios::trunc);
    for (const auto &record : finances_) {
      out << record.income << '\t' << record.outcome << '\n';
    }
  }

  int current_privilege() const {
    if (login_stack_.empty()) {
      return 0;
    }
    return login_stack_.back().privilege;
  }

  std::optional<std::string> &current_selected() {
    return login_stack_.back().selected_isbn;
  }

  const User *find_user(const std::string &id) const {
    auto it = users_.find(id);
    if (it == users_.end()) {
      return nullptr;
    }
    return &it->second;
  }

  Book *find_book(const std::string &isbn) {
    auto it = books_.find(isbn);
    if (it == books_.end()) {
      return nullptr;
    }
    return &it->second;
  }

  bool user_logged_in(const std::string &id) const {
    for (const auto &session : login_stack_) {
      if (session.user_id == id) {
        return true;
      }
    }
    return false;
  }

  std::vector<std::string> tokenize(const std::string &line, bool &ok) const {
    std::vector<std::string> tokens;
    std::string current;
    bool in_quote = false;
    ok = true;
    for (char ch : line) {
      if (ch == ' ') {
        if (in_quote) {
          current.push_back(ch);
        } else if (!current.empty()) {
          tokens.push_back(current);
          current.clear();
        }
      } else if (ch == '"') {
        in_quote = !in_quote;
        current.push_back(ch);
      } else {
        current.push_back(ch);
      }
    }
    if (in_quote) {
      ok = false;
      return {};
    }
    if (!current.empty()) {
      tokens.push_back(current);
    }
    return tokens;
  }

  bool execute(const std::string &line) {
    bool ok = false;
    auto tokens = tokenize(line, ok);
    if (!ok || tokens.empty()) {
      return false;
    }
    const std::string &cmd = tokens[0];
    if (cmd == "su") return cmd_su(tokens);
    if (cmd == "logout") return cmd_logout(tokens);
    if (cmd == "register") return cmd_register(tokens);
    if (cmd == "passwd") return cmd_passwd(tokens);
    if (cmd == "useradd") return cmd_useradd(tokens);
    if (cmd == "delete") return cmd_delete(tokens);
    if (cmd == "show") return cmd_show(tokens);
    if (cmd == "buy") return cmd_buy(tokens);
    if (cmd == "select") return cmd_select(tokens);
    if (cmd == "modify") return cmd_modify(tokens);
    if (cmd == "import") return cmd_import(tokens);
    if (cmd == "report") return cmd_report(tokens);
    if (cmd == "log") return cmd_log(tokens);
    return false;
  }

  bool cmd_su(const std::vector<std::string> &tokens) {
    if (tokens.size() != 2 && tokens.size() != 3) {
      return false;
    }
    if (!valid_identifier(tokens[1], 30)) {
      return false;
    }
    const User *user = find_user(tokens[1]);
    if (user == nullptr) {
      return false;
    }
    if (tokens.size() == 2) {
      if (current_privilege() <= user->privilege) {
        return false;
      }
    } else {
      if (!valid_identifier(tokens[2], 30) || tokens[2] != user->password) {
        return false;
      }
    }
    login_stack_.push_back({user->id, user->privilege, std::nullopt});
    return true;
  }

  bool cmd_logout(const std::vector<std::string> &tokens) {
    if (tokens.size() != 1 || login_stack_.empty()) {
      return false;
    }
    login_stack_.pop_back();
    return true;
  }

  bool cmd_register(const std::vector<std::string> &tokens) {
    if (tokens.size() != 4) {
      return false;
    }
    if (!valid_identifier(tokens[1], 30) || !valid_identifier(tokens[2], 30) ||
        !valid_ascii_visible(tokens[3], 30)) {
      return false;
    }
    if (users_.count(tokens[1]) != 0) {
      return false;
    }
    users_[tokens[1]] = User{tokens[1], tokens[2], tokens[3], 1};
    save_users();
    return true;
  }

  bool cmd_passwd(const std::vector<std::string> &tokens) {
    if (tokens.size() != 3 && tokens.size() != 4) {
      return false;
    }
    if (current_privilege() < 1 || !valid_identifier(tokens[1], 30)) {
      return false;
    }
    auto it = users_.find(tokens[1]);
    if (it == users_.end()) {
      return false;
    }
    if (tokens.size() == 3) {
      if (current_privilege() != 7 || !valid_identifier(tokens[2], 30)) {
        return false;
      }
      it->second.password = tokens[2];
    } else {
      if (!valid_identifier(tokens[2], 30) || !valid_identifier(tokens[3], 30) ||
          it->second.password != tokens[2]) {
        return false;
      }
      it->second.password = tokens[3];
    }
    save_users();
    return true;
  }

  bool cmd_useradd(const std::vector<std::string> &tokens) {
    if (tokens.size() != 5 || current_privilege() < 3) {
      return false;
    }
    if (!valid_identifier(tokens[1], 30) || !valid_identifier(tokens[2], 30) ||
        !valid_ascii_visible(tokens[4], 30) || tokens[3].size() != 1 ||
        !std::isdigit(static_cast<unsigned char>(tokens[3][0]))) {
      return false;
    }
    int privilege = tokens[3][0] - '0';
    if ((privilege != 1 && privilege != 3) || privilege >= current_privilege()) {
      return false;
    }
    if (users_.count(tokens[1]) != 0) {
      return false;
    }
    users_[tokens[1]] = User{tokens[1], tokens[2], tokens[4], privilege};
    save_users();
    return true;
  }

  bool cmd_delete(const std::vector<std::string> &tokens) {
    if (tokens.size() != 2 || current_privilege() < 7 || !valid_identifier(tokens[1], 30)) {
      return false;
    }
    auto it = users_.find(tokens[1]);
    if (it == users_.end() || user_logged_in(tokens[1])) {
      return false;
    }
    users_.erase(it);
    save_users();
    return true;
  }

  void print_book(const Book &book) const {
    std::cout << book.isbn << '\t' << book.name << '\t' << book.author << '\t'
              << book.keyword << '\t' << format_money(book.price) << '\t' << book.stock << '\n';
  }

  bool cmd_show(const std::vector<std::string> &tokens) {
    if (tokens.size() == 2 && tokens[1] == "finance") {
      return cmd_show_finance(tokens);
    }
    if (tokens.size() == 3 && tokens[1] == "finance") {
      return cmd_show_finance(tokens);
    }
    if (current_privilege() < 1) {
      return false;
    }
    if (tokens.size() > 2) {
      return false;
    }
    std::vector<const Book *> matched;
    if (tokens.size() == 1) {
      for (const auto &[isbn, book] : books_) {
        matched.push_back(&book);
      }
    } else {
      const std::string &arg = tokens[1];
      if (arg.rfind("-ISBN=", 0) == 0) {
        std::string value = arg.substr(6);
        if (!valid_ascii_visible(value, 20)) return false;
        auto it = books_.find(value);
        if (it != books_.end()) matched.push_back(&it->second);
      } else if (arg.rfind("-name=\"", 0) == 0 && arg.size() >= 8 && arg.back() == '"') {
        std::string value = arg.substr(7, arg.size() - 8);
        if (!valid_ascii_no_quote(value, 60)) return false;
        for (const auto &[isbn, book] : books_) if (book.name == value) matched.push_back(&book);
      } else if (arg.rfind("-author=\"", 0) == 0 && arg.size() >= 10 && arg.back() == '"') {
        std::string value = arg.substr(9, arg.size() - 10);
        if (!valid_ascii_no_quote(value, 60)) return false;
        for (const auto &[isbn, book] : books_) if (book.author == value) matched.push_back(&book);
      } else if (arg.rfind("-keyword=\"", 0) == 0 && arg.size() >= 11 && arg.back() == '"') {
        std::string value = arg.substr(10, arg.size() - 11);
        if (!valid_ascii_no_quote(value, 60)) return false;
        if (value.find('|') != std::string::npos) return false;
        for (const auto &[isbn, book] : books_) {
          for (const auto &part : split(book.keyword, '|')) {
            if (part == value) {
              matched.push_back(&book);
              break;
            }
          }
        }
      } else {
        return false;
      }
    }
    if (matched.empty()) {
      std::cout << '\n';
      return true;
    }
    for (const Book *book : matched) {
      print_book(*book);
    }
    return true;
  }

  bool cmd_buy(const std::vector<std::string> &tokens) {
    if (tokens.size() != 3 || current_privilege() < 1 || !valid_ascii_visible(tokens[1], 20)) {
      return false;
    }
    int quantity = 0;
    if (!parse_positive_int(tokens[2], quantity)) {
      return false;
    }
    auto it = books_.find(tokens[1]);
    if (it == books_.end() || it->second.stock < quantity) {
      return false;
    }
    it->second.stock -= quantity;
    long long total = it->second.price * quantity;
    finances_.push_back({total, 0});
    save_books();
    save_finance();
    std::cout << format_money(total) << '\n';
    return true;
  }

  bool cmd_select(const std::vector<std::string> &tokens) {
    if (tokens.size() != 2 || current_privilege() < 3 || !valid_ascii_visible(tokens[1], 20)) {
      return false;
    }
    auto [it, inserted] = books_.emplace(tokens[1], Book{tokens[1], "", "", "", 0, 0});
    if (inserted) {
      save_books();
    }
    current_selected() = tokens[1];
    return true;
  }

  bool parse_keywords_unique(const std::string &value) const {
    auto parts = split(value, '|');
    if (parts.empty()) return false;
    std::unordered_set<std::string> seen;
    for (const auto &part : parts) {
      if (part.empty()) return false;
      if (!seen.insert(part).second) return false;
    }
    return true;
  }

  bool cmd_modify(const std::vector<std::string> &tokens) {
    if (tokens.size() < 2 || current_privilege() < 3 || !current_selected().has_value()) {
      return false;
    }
    std::optional<std::string> new_isbn;
    std::optional<std::string> new_name;
    std::optional<std::string> new_author;
    std::optional<std::string> new_keyword;
    std::optional<long long> new_price;
    std::set<std::string> seen;
    for (std::size_t i = 1; i < tokens.size(); ++i) {
      const std::string &arg = tokens[i];
      if (arg.rfind("-ISBN=", 0) == 0) {
        if (!seen.insert("ISBN").second) return false;
        std::string value = arg.substr(6);
        if (!valid_ascii_visible(value, 20)) return false;
        new_isbn = value;
      } else if (arg.rfind("-name=\"", 0) == 0 && arg.size() >= 8 && arg.back() == '"') {
        if (!seen.insert("name").second) return false;
        std::string value = arg.substr(7, arg.size() - 8);
        if (!valid_ascii_no_quote(value, 60)) return false;
        new_name = value;
      } else if (arg.rfind("-author=\"", 0) == 0 && arg.size() >= 10 && arg.back() == '"') {
        if (!seen.insert("author").second) return false;
        std::string value = arg.substr(9, arg.size() - 10);
        if (!valid_ascii_no_quote(value, 60)) return false;
        new_author = value;
      } else if (arg.rfind("-keyword=\"", 0) == 0 && arg.size() >= 11 && arg.back() == '"') {
        if (!seen.insert("keyword").second) return false;
        std::string value = arg.substr(10, arg.size() - 11);
        if (!valid_ascii_no_quote(value, 60) || !parse_keywords_unique(value)) return false;
        new_keyword = value;
      } else if (arg.rfind("-price=", 0) == 0) {
        if (!seen.insert("price").second) return false;
        long long price = 0;
        if (!parse_money_strict(arg.substr(7), price, false)) return false;
        new_price = price;
      } else {
        return false;
      }
    }
    std::string old_isbn = *current_selected();
    auto it = books_.find(old_isbn);
    if (it == books_.end()) return false;
    if (new_isbn.has_value()) {
      if (*new_isbn == old_isbn) return false;
      if (books_.count(*new_isbn) != 0) return false;
    }
    Book updated = it->second;
    if (new_name.has_value()) updated.name = *new_name;
    if (new_author.has_value()) updated.author = *new_author;
    if (new_keyword.has_value()) updated.keyword = *new_keyword;
    if (new_price.has_value()) updated.price = *new_price;
    if (new_isbn.has_value()) {
      updated.isbn = *new_isbn;
      books_.erase(it);
      books_[updated.isbn] = updated;
      current_selected() = updated.isbn;
    } else {
      it->second = updated;
    }
    save_books();
    return true;
  }

  bool cmd_import(const std::vector<std::string> &tokens) {
    if (tokens.size() != 3 || current_privilege() < 3 || !current_selected().has_value()) {
      return false;
    }
    int quantity = 0;
    long long total_cost = 0;
    if (!parse_positive_int(tokens[1], quantity) || !parse_money_strict(tokens[2], total_cost, true)) {
      return false;
    }
    auto it = books_.find(*current_selected());
    if (it == books_.end()) return false;
    it->second.stock += quantity;
    finances_.push_back({0, total_cost});
    save_books();
    save_finance();
    return true;
  }

  bool cmd_show_finance(const std::vector<std::string> &tokens) {
    if (current_privilege() < 7) {
      return false;
    }
    int count = static_cast<int>(finances_.size());
    if (tokens.size() == 3) {
      if (!parse_nonnegative_int(tokens[2], count)) {
        return false;
      }
      if (count > static_cast<int>(finances_.size())) {
        return false;
      }
    } else if (tokens.size() != 2) {
      return false;
    }
    if (count == 0 && tokens.size() == 3) {
      std::cout << '\n';
      return true;
    }
    long long income = 0;
    long long outcome = 0;
    for (int i = static_cast<int>(finances_.size()) - count; i < static_cast<int>(finances_.size()); ++i) {
      if (i >= 0) {
        income += finances_[i].income;
        outcome += finances_[i].outcome;
      }
    }
    std::cout << "+ " << format_money(income) << " - " << format_money(outcome) << '\n';
    return true;
  }

  bool cmd_report(const std::vector<std::string> &tokens) {
    if (tokens.size() != 2 || current_privilege() < 7) {
      return false;
    }
    if (tokens[1] == "finance" || tokens[1] == "employee") {
      std::cout << '\n';
      return true;
    }
    return false;
  }

  bool cmd_log(const std::vector<std::string> &tokens) {
    if (tokens.size() != 1 || current_privilege() < 7) {
      return false;
    }
    std::cout << '\n';
    return true;
  }
};

}  // namespace

int main() {
  std::ios::sync_with_stdio(false);
  std::cin.tie(nullptr);
  Store store;
  store.run();
  return 0;
}
