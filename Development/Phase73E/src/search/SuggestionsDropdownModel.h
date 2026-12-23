#pragma once
#include <string>
#include <vector>

namespace phase73e {

struct DropdownState {
  std::string query;
  std::vector<std::string> suggestions;
  int selected_index = -1; // -1 = none
  bool open = false;
  bool loading = false;
  std::string error;
};

class SuggestionsDropdownModel {
 public:
  void SetLoading(const std::string& query);
  void SetSuggestions(const std::string& query, const std::vector<std::string>& suggestions);
  void SetError(const std::string& query, const std::string& error);
  void Close();
  void MoveSelection(int delta); // +1 down, -1 up
  std::string SelectedOrQuery() const;
  bool HasSelection() const;
  const DropdownState& state() const { return state_; }
 private:
  DropdownState state_;
};

} // namespace phase73e
