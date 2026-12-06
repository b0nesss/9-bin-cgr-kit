// cgr_run: run a full CGR analysis from a configuration file.
//   cgr_run <config.ini>      run the pipeline
//   cgr_run --list            list every component name usable in config files

#include "cgr/cgr.hpp"

#include <iostream>

int main(int argc, char** argv) {
    using namespace cgr;
    if (argc < 2 || std::string(argv[1]) == "-h" || std::string(argv[1]) == "--help") {
        std::cout << "usage: cgr_run <config.ini>\n       cgr_run --list\n";
        return argc < 2 ? 1 : 0;
    }
    if (std::string(argv[1]) == "--list") {
        auto& r = Registry::instance();
        auto print = [](const char* what, const std::vector<std::string>& names) {
            std::cout << what << ":";
            for (const auto& n : names) std::cout << ' ' << n;
            std::cout << '\n';
        };
        print("binners    ", r.binners.names());
        print("attributes ", r.attributes.names());
        print("segmenters ", r.segmenters.names());
        print("measures   ", r.measures.names());
        print("exporters  ", r.exporters.names());
        print("surrogates ", r.surrogates.names());
        return 0;
    }
    try {
        Pipeline pipeline(Config::load(argv[1]));
        auto result = pipeline.run(&std::cout);
        std::cout << "\nWrote " << result.files.size() << " files to " << result.output_dir.string() << '\n';
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "error: " << e.what() << '\n';
        return 2;
    }
}
