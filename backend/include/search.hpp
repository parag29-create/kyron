#pragma once
#include <string>

// Returns the question unchanged if no web lookup is needed.
// Otherwise returns a prompt with web results + the question.
std::string augment_with_web(const std::string& text);