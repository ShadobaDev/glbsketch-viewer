/**
 * \file src/arguments.cpp
 * \brief Reads the arguments an assistant gave a tool.
 *
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * \author ShadobaDev <shadobadev@gmail.com>
 * \date 2026-12-30
 *
 * \copyright Copyright (c) 2026 Bartlomiej Mucha <shadobadev@gmail.com>
 */

#include "arguments.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>

namespace viewer {

namespace {

using nlohmann::json;

[[noreturn]] void refuse(const std::string& name, const std::string& what)
{
    throw std::invalid_argument(name + " is to be " + what + '.');
}

float numberIn(const json& value, const std::string& name, float least, float most)
{
    const std::string what = std::format("a number from {} to {}", least, most);
    if (!value.is_number())
        refuse(name, what);
    const auto number = value.get<double>();
    if (!(number >= least && number <= most))
        refuse(name, what);
    return static_cast<float>(number);
}

std::vector<float> numbersIn(const json& value, const std::string& name, std::size_t count, float least, float most)
{
    if (!value.is_array() || value.size() != count)
        refuse(name, std::format("a list of {} numbers", count));
    std::vector<float> out;
    for (const json& one : value)
        out.push_back(numberIn(one, "Each of " + name, least, most));
    return out;
}

} // namespace

const json* Arguments::find(const std::string& name)
{
    m_asked.insert(name);
    const auto it = m_given.find(name);
    return it == m_given.end() || it->is_null() ? nullptr : &*it;
}

bool Arguments::has(const std::string& name)
{
    return find(name) != nullptr;
}

std::optional<std::string> Arguments::words(const std::string& name)
{
    const json* value = find(name);
    if (!value)
        return std::nullopt;
    if (!value->is_string())
        refuse(name, "text");
    return value->get<std::string>();
}

std::vector<std::string> Arguments::list(const std::string& name)
{
    std::vector<std::string> out;
    if (const json* value = find(name)) {
        if (!value->is_array())
            refuse(name, "a list of names");
        for (const json& one : *value) {
            if (!one.is_string())
                refuse(name, "a list of names");
            out.push_back(one.get<std::string>());
        }
    }
    return out;
}

bool Arguments::yes(const std::string& name)
{
    const json* value = find(name);
    if (value && !value->is_boolean())
        refuse(name, "true or false");
    return value && value->get<bool>();
}

std::optional<float> Arguments::number(const std::string& name, float least, float most)
{
    const json* value = find(name);
    return value ? std::optional(numberIn(*value, name, least, most)) : std::nullopt;
}

std::optional<std::vector<float>> Arguments::numbers(const std::string& name, std::size_t count, float least, float most)
{
    const json* value = find(name);
    return value ? std::optional(numbersIn(*value, name, count, least, most)) : std::nullopt;
}

std::vector<std::vector<float>> Arguments::rows(const std::string& name, std::size_t most, std::size_t count, float low, float high)
{
    const json* value = find(name);
    if (!value || !value->is_array() || value->empty() || value->size() > most)
        refuse(name, std::format("a list of 1 to {} lists of {} numbers", most, count));
    std::vector<std::vector<float>> out;
    for (const json& one : *value)
        out.push_back(numbersIn(one, "A list in " + name, count, low, high));
    return out;
}

std::vector<json> Arguments::objects(const std::string& name, std::size_t most)
{
    const json* value = find(name);
    if (!value)
        return {};
    if (!value->is_array() || value->empty() || value->size() > most || !std::ranges::all_of(*value, &json::is_object))
        refuse(name, std::format("a list of 1 to {} objects", most));
    return {value->begin(), value->end()};
}

void Arguments::nothingElse() const
{
    for (const auto& [name, value] : m_given.items())
        if (!m_asked.contains(name))
            throw std::invalid_argument("There is no argument " + name + '.');
}

} // namespace viewer
