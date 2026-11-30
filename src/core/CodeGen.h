#pragma once

#include <string>

#include "Semantic.h"

namespace minipy {

std::string generateCpp(const CheckedProgram& program, const std::string& sourceName = "");

std::string cppStringLiteral(const std::string& value);

}
