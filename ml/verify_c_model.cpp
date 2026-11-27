#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <cmath>
#include <iomanip>

// Mock Arduino types for desktop C++ testing
typedef std::string String;
#define isnan std::isnan

#include "output/crop_model.h"

struct Sample {
    float n, p, k, temp, hum, ph, rain;
    std::string label;
};

int main() {
    std::ifstream file("data/Crop_recommendation.csv");
    if (!file.is_open()) {
        std::cerr << "Failed to open CSV\n";
        return 1;
    }

    std::string line;
    // Skip header
    std::getline(file, line);

    std::vector<Sample> dataset;
    while (std::getline(file, line)) {
        if (line.empty()) continue;
        std::stringstream ss(line);
        std::string n_s, p_s, k_s, t_s, h_s, ph_s, r_s, label;
        std::getline(ss, n_s, ',');
        std::getline(ss, p_s, ',');
        std::getline(ss, k_s, ',');
        std::getline(ss, t_s, ',');
        std::getline(ss, h_s, ',');
        std::getline(ss, ph_s, ',');
        std::getline(ss, r_s, ',');
        std::getline(ss, label, ',');
        // trim whitespace/carriage returns
        while (!label.empty() && (label.back() == '\r' || label.back() == ' ' || label.back() == '\n')) {
            label.pop_back();
        }

        Sample s;
        s.n = std::stof(n_s);
        s.p = std::stof(p_s);
        s.k = std::stof(k_s);
        s.temp = std::stof(t_s);
        s.hum = std::stof(h_s);
        s.ph = std::stof(ph_s);
        s.rain = std::stof(r_s);
        s.label = label;
        dataset.push_back(s);
    }

    std::cout << "Loaded " << dataset.size() << " samples from CSV for C++ verification.\n";

    int correct = 0;
    int total = dataset.size();
    float total_depth = 0;

    for (const auto& s : dataset) {
        String warning;
        CropPredictionResult res = predictCrop(s.n, s.p, s.k, s.temp, s.hum, s.ph, s.rain, warning);
        if (std::string(res.crop) == s.label) {
            correct++;
        }
        total_depth += res.path_depth;
    }

    double acc = (double)correct / total * 100.0;
    std::cout << "=========================================================\n";
    std::cout << " C++ INFERENCE VERIFICATION RESULTS\n";
    std::cout << "=========================================================\n";
    std::cout << " Total samples evaluated : " << total << "\n";
    std::cout << " Correctly predicted     : " << correct << "\n";
    std::cout << " Accuracy on full dataset: " << std::fixed << std::setprecision(2) << acc << "%\n";
    std::cout << " Average decision depth  : " << (total_depth / total) << " comparisons\n";
    std::cout << " Status                  : " << (acc >= 98.0 ? "EXCELLENT PASS" : "CHECK") << "\n";
    std::cout << "=========================================================\n";

    // Test invalid input handling
    String warn1;
    CropPredictionResult inv1 = predictCrop(NAN, 50, 50, 25, 70, 6.5, 100, warn1);
    std::cout << "Test NaN Input: valid=" << inv1.valid << ", err=" << (inv1.error_message ? inv1.error_message : "none") << "\n";

    String warn2;
    CropPredictionResult out_range = predictCrop(500, 50, 50, 25, 70, 6.5, 100, warn2);
    std::cout << "Test Out-Of-Range: valid=" << out_range.valid << ", warning=\"" << warn2 << "\"\n";

    return (acc >= 98.0 && !inv1.valid) ? 0 : 1;
}
