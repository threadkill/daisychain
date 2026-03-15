// MIT License
// Copyright (c) 2025 Stephen J. Parker
// SPDX-License-Identifier: MIT
// See LICENSE file for full license text.

#include "commandlinenode.h"
#include "distronode.h"
#include "filelistnode.h"
#include "filternode.h"
#include "graph.h"
#include "logger.h"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#ifndef _WIN32
#include <unistd.h>
#endif

using daisychain::CommandLineNode;
using daisychain::DistroNode;
using daisychain::FileListNode;
using daisychain::FilterNode;
using daisychain::Graph;
using daisychain::Node;

namespace fs = std::filesystem;

namespace {

struct TestFailure : std::runtime_error
{
    using std::runtime_error::runtime_error;
};


void
require (bool condition, const std::string& message)
{
    if (!condition) {
        throw TestFailure (message);
    }
}


class TempDir
{
public:
    TempDir()
    {
#ifdef _WIN32
        auto base = fs::temp_directory_path() / fs::path ("daisychain-tests");
        fs::create_directories (base);
        path_ = base / fs::path ("test-" + daisychain::m_gen_uuid());
        fs::create_directories (path_);
#else
        auto pattern = (fs::temp_directory_path() / "daisychain-tests-XXXXXX").string();
        std::vector<char> buffer (pattern.begin(), pattern.end());
        buffer.push_back ('\0');
        auto* created = mkdtemp (buffer.data());
        require (created != nullptr, "Failed to create temp directory.");
        path_ = created;
#endif
    }

    ~TempDir()
    {
        std::error_code error;
        fs::remove_all (path_, error);
    }

    [[nodiscard]] const fs::path& path() const { return path_; }

private:
    fs::path path_;
};


std::string
shell_quote (const fs::path& path)
{
    auto quoted = path.string();
    size_t pos = 0;
    while ((pos = quoted.find ('\'', pos)) != std::string::npos) {
        quoted.replace (pos, 1, "'\\''");
        pos += 4;
    }

    return "'" + quoted + "'";
}


void
write_lines (const fs::path& path, const std::vector<std::string>& lines)
{
    std::ofstream out (path);
    require (out.is_open(), "Failed to open file for writing: " + path.string());

    for (const auto& line : lines) {
        out << line << '\n';
    }
}


std::vector<std::string>
read_lines (const fs::path& path)
{
    std::ifstream in (path);
    require (in.is_open(), "Failed to open file for reading: " + path.string());

    std::vector<std::string> lines;
    std::string line;
    while (std::getline (in, line)) {
        lines.push_back (line);
    }

    return lines;
}


void
assert_sorted_equal (std::vector<std::string> actual,
                     std::vector<std::string> expected,
                     const std::string& context)
{
    std::sort (actual.begin(), actual.end());
    std::sort (expected.begin(), expected.end());
    require (actual == expected, context);
}


std::shared_ptr<CommandLineNode>
make_append_node (const fs::path& output_path)
{
    auto command = std::make_shared<CommandLineNode> (
        "printf '%s\\n' \"$INPUT\" >> " + shell_quote (output_path));
    command->set_name ("append");
    return command;
}


void
test_filelist_distro_preserves_all_lines()
{
    TempDir temp_dir;
    auto input_path = temp_dir.path() / "filelist.txt";
    auto output_path = temp_dir.path() / "result.txt";

    std::vector<std::string> lines;
    lines.reserve (108);
    for (int i = 0; i < 108; ++i) {
        lines.push_back ("line-" + std::to_string (i));
    }
    write_lines (input_path, lines);

    Graph graph;
    auto filelist = std::make_shared<FileListNode>();
    auto distro = std::make_shared<DistroNode>();
    auto left = std::make_shared<CommandLineNode> ("printf '%s\\n' \"$INPUT\"");
    auto right = std::make_shared<CommandLineNode> ("printf '%s\\n' \"$INPUT\"");
    auto sink = make_append_node (output_path);

    require (graph.AddNode (filelist), "Failed to add FileList node.");
    require (graph.AddNode (distro), "Failed to add Distro node.");
    require (graph.AddNode (left), "Failed to add left command node.");
    require (graph.AddNode (right), "Failed to add right command node.");
    require (graph.AddNode (sink), "Failed to add sink command node.");

    require (graph.Connect (filelist->id(), distro->id()), "Failed to connect FileList -> Distro.");
    require (graph.Connect (distro->id(), left->id()), "Failed to connect Distro -> left.");
    require (graph.Connect (distro->id(), right->id()), "Failed to connect Distro -> right.");
    require (graph.Connect (left->id(), sink->id()), "Failed to connect left -> sink.");
    require (graph.Connect (right->id(), sink->id()), "Failed to connect right -> sink.");

    graph.set_cleanup_flag (true);
    require (graph.Execute (input_path.string()), "Graph execution failed for FileList/Distro regression.");

    auto output_lines = read_lines (output_path);
    require (output_lines.size() == lines.size(), "FileList/Distro regression dropped lines.");
    assert_sorted_equal (output_lines, lines, "FileList/Distro regression produced wrong lines.");
}


void
test_fan_in_from_multiple_roots()
{
    TempDir temp_dir;
    auto output_path = temp_dir.path() / "fanin.txt";

    std::vector<std::string> inputs = {"apple", "banana", "carrot", "berry"};
    std::vector<std::string> expected = {"apple", "banana", "berry"};

    Graph graph;
    auto filter_a = std::make_shared<FilterNode> ("a*", false, false);
    auto filter_b = std::make_shared<FilterNode> ("b*", false, false);
    auto sink = make_append_node (output_path);

    require (graph.AddNode (filter_a), "Failed to add first filter node.");
    require (graph.AddNode (filter_b), "Failed to add second filter node.");
    require (graph.AddNode (sink), "Failed to add fan-in sink node.");

    require (graph.Connect (filter_a->id(), sink->id()), "Failed to connect first filter -> sink.");
    require (graph.Connect (filter_b->id(), sink->id()), "Failed to connect second filter -> sink.");

    graph.set_cleanup_flag (true);
    require (graph.Execute (m_join (inputs, "\n")), "Graph execution failed for fan-in test.");

    auto output_lines = read_lines (output_path);
    require (output_lines.size() == expected.size(), "Fan-in test produced the wrong number of lines.");
    assert_sorted_equal (output_lines, expected, "Fan-in test produced unexpected output.");
}


int
run_test (const std::string& name, const std::function<void()>& test_fn)
{
    try {
        test_fn();
        std::cout << "[PASS] " << name << '\n';
        return 0;
    }
    catch (const std::exception& error) {
        std::cerr << "[FAIL] " << name << ": " << error.what() << '\n';
        return 1;
    }
}

} // namespace


int
main()
{
    configureLogger ("off");

    int failures = 0;
    failures += run_test ("filelist_distro_preserves_all_lines", test_filelist_distro_preserves_all_lines);
    failures += run_test ("fan_in_from_multiple_roots", test_fan_in_from_multiple_roots);

    if (failures != 0) {
        std::cerr << failures << " test(s) failed.\n";
        return EXIT_FAILURE;
    }

    std::cout << "All regression tests passed.\n";
    return EXIT_SUCCESS;
}
