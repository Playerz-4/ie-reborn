#include "search/SuggestionsDropdownModel.h"

namespace phase73e {

void SuggestionsDropdownModel::SetLoading(const std::string& query) {
  state_.query = query;
  state_.loading = true;
  state_.open = !query.empty();
  state_.error.clear();
  // keep old suggestions? clear to avoid stale display
  state_.suggestions.clear();
  state_.selected_index = -1;
}
void SuggestionsDropdownModel::SetSuggestions(const std::string& query, const std::vector<std::string>& suggestions) {
  // stale response guard
  if (query != state_.query) return;
  state_.loading = false;
  state_.error.clear();
  state_.suggestions = suggestions;
  state_.selected_index = -1;
  state_.open = !suggestions.empty();
}
void SuggestionsDropdownModel::SetError(const std::string& query, const std::string& error) {
  if (query != state_.query) return;
  state_.loading = false;
  state_.suggestions.clear();
  state_.selected_index = -1;
  state_.error = error;
  state_.open = false; // close/clear on error
}
void SuggestionsDropdownModel::Close() {
  state_.open = false;
  state_.loading = false;
  state_.selected_index = -1;
}
void SuggestionsDropdownModel::MoveSelection(int delta) {
  if (!state_.open || state_.suggestions.empty()) return;
  int n = static_cast<int>(state_.suggestions.size());
  if (state_.selected_index < 0) {
    state_.selected_index = (delta > 0) ? 0 : (n - 1);
    return;
  }
  int next = state_.selected_index + delta;
  if (next < 0) next = n - 1;
  if (next >= n) next = 0;
  state_.selected_index = next;
}
std::string SuggestionsDropdownModel::SelectedOrQuery() const {
  if (state_.selected_index >= 0 && state_.selected_index < static_cast<int>(state_.suggestions.size()))
    return state_.suggestions[state_.selected_index];
  return state_.query;
}
bool SuggestionsDropdownModel::HasSelection() const {
  return state_.selected_index >= 0 && state_.selected_index < static_cast<int>(state_.suggestions.size());
}

} // namespace phase73e
