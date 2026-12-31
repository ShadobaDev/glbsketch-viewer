/**
 * \file src/arguments.hpp
 * \brief Reads the arguments an assistant gave a tool.
 *
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * \author ShadobaDev <shadobadev@gmail.com>
 * \date 2026-12-30
 *
 * \copyright Copyright (c) 2026 Bartlomiej Mucha <shadobadev@gmail.com>
 */

#ifndef GLBSKETCH_VIEWER_ARGUMENTS_HPP
#define GLBSKETCH_VIEWER_ARGUMENTS_HPP

#include <nlohmann/json.hpp>

#include <optional>
#include <set>
#include <string>
#include <vector>

namespace viewer {

/**
 * \class Arguments
 * \brief The arguments of one call, each asked for by its name.
 *
 * What is not as it should be is thrown as std::invalid_argument, in a sentence that tells the assistant how to put it right.
 */
class Arguments {
public:
    explicit Arguments(const nlohmann::json& given) : m_given(given) {}

    [[nodiscard]] bool has(const std::string& name);
    [[nodiscard]] std::optional<std::string> words(const std::string& name);
    [[nodiscard]] std::vector<std::string> list(const std::string& name); //!< Of texts; empty when not given.
    [[nodiscard]] bool yes(const std::string& name);                      //!< False when not given.
    [[nodiscard]] std::optional<float> number(const std::string& name, float least, float most);
    /// So many numbers in a list.
    [[nodiscard]] std::optional<std::vector<float>> numbers(const std::string& name, std::size_t count, float least, float most);
    /// Lists of so many numbers in a list, at least one and at most \p most of them.
    [[nodiscard]] std::vector<std::vector<float>> rows(const std::string& name, std::size_t most, std::size_t count, float low, float high);

    /// Objects in a list, at least one and at most \p most of them; empty when not given.
    [[nodiscard]] std::vector<nlohmann::json> objects(const std::string& name, std::size_t most);

    /// Throws when something was given that nobody asked for: a name spelt wrong is not passed over.
    void nothingElse() const;

private:
    [[nodiscard]] const nlohmann::json* find(const std::string& name);

    const nlohmann::json& m_given;
    std::set<std::string> m_asked;
};

} // namespace viewer

#endif // GLBSKETCH_VIEWER_ARGUMENTS_HPP
