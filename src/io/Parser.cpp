#include "io/Parser.hpp"

#include <fstream>
#include <sstream>
#include <stdexcept>
#include <unordered_map>

Problem Parser::parseProblem(const std::string& blockFile,
                             const std::string& netsFile) {
    Problem problem;
    problem.numLayers = 1;

    std::unordered_map<std::string, int> nameToId;

    {
        std::ifstream fin(blockFile);
        if (!fin) {
            throw std::runtime_error("Cannot open block file: " + blockFile);
        }

        std::string token;
        int numBlocks = 0;

        while (fin >> token) {
            if (token == "Outline:") {
                fin >> problem.outlineWidth >> problem.outlineHeight;
            } else if (token == "NumBlocks:") {
                fin >> numBlocks;
            } else if (token == "NumLayers:") {
                fin >> problem.numLayers;
            } else if (token == "NumTerminals:") {
                int dummy = 0;
                fin >> dummy;
                break;
            }
        }

        if (numBlocks <= 0) {
            throw std::runtime_error("Invalid NumBlocks in " + blockFile);
        }

        for (int i = 0; i < numBlocks; ++i) {
            std::string name;
            int w = 0, h = 0;
            fin >> name >> w >> h;

            if (!fin) {
                throw std::runtime_error("Invalid block entry in " + blockFile);
            }

            Module m;
            m.id = i;
            m.name = name;
            m.width = w;
            m.height = h;

            nameToId[name] = i;
            problem.modules.push_back(m);
        }
    }

    {
        std::ifstream fin(netsFile);
        if (!fin) {
            throw std::runtime_error("Cannot open nets file: " + netsFile);
        }

        std::string token;
        int numNets = 0;

        fin >> token;
        if (token != "NumNets:") {
            throw std::runtime_error("Expected NumNets: in " + netsFile);
        }
        fin >> numNets;

        for (int i = 0; i < numNets; ++i) {
            fin >> token;
            if (token != "NetDegree:") {
                throw std::runtime_error("Expected NetDegree: in " + netsFile);
            }

            int degree = 0;
            fin >> degree;

            Net net;
            for (int j = 0; j < degree; ++j) {
                std::string name;
                fin >> name;

                auto it = nameToId.find(name);
                if (it != nameToId.end()) {
                    net.moduleIds.push_back(it->second);
                }
            }

            if (net.moduleIds.size() >= 2) {
                problem.nets.push_back(net);
            }
        }
    }

    return problem;
}
