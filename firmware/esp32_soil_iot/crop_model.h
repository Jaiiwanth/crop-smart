// ================================================================
// CROP SMART — Embedded Decision Tree Inference Code
// Auto-generated from Scikit-Learn DecisionTreeClassifier
// Classes: 22 | Features: 7 | Nodes: 75
// ================================================================

#ifndef CROP_MODEL_H
#define CROP_MODEL_H

#include <cmath>

#ifdef ARDUINO
#include <Arduino.h>
#else
#include <string>
typedef std::string String;
#endif

using std::isnan;

#define MODEL_NAME "CROP-SMART-CropDecisionTree-v2.0"
#define MODEL_VERSION "2.0.1"
#define MODEL_NUM_CLASSES 22
#define MODEL_NUM_FEATURES 7
#define MODEL_TOTAL_NODES 75
#define MODEL_MAX_DEPTH 17

static const char* const MODEL_FEATURE_NAMES[MODEL_NUM_FEATURES] = {
    "N",
    "P",
    "K",
    "temperature",
    "humidity",
    "ph",
    "rainfall",
};

static const char* const MODEL_CROP_CLASSES[MODEL_NUM_CLASSES] = {
    "apple",
    "banana",
    "blackgram",
    "chickpea",
    "coconut",
    "coffee",
    "cotton",
    "grapes",
    "jute",
    "kidneybeans",
    "lentil",
    "maize",
    "mango",
    "mothbeans",
    "mungbean",
    "muskmelon",
    "orange",
    "papaya",
    "pigeonpeas",
    "pomegranate",
    "rice",
    "watermelon",
};

struct CropPredictionResult {
    const char* crop;
    int class_id;
    float confidence;
    int path_depth;
    bool valid;
    const char* error_message;
};

// Supported feature validation ranges (derived from training dataset)
struct FeatureLimit { float min_val; float max_val; const char* name; const char* unit; };
static const FeatureLimit MODEL_LIMITS[MODEL_NUM_FEATURES] = {
    { 0.00f, 140.00f, "N", "kg/ha" },
    { 5.00f, 145.00f, "P", "kg/ha" },
    { 5.00f, 205.00f, "K", "kg/ha" },
    { 8.83f, 43.68f, "temperature", "°C" },
    { 14.26f, 99.98f, "humidity", "%" },
    { 3.50f, 9.94f, "ph", "pH" },
    { 20.21f, 298.56f, "rainfall", "mm" },
};

// Hardened fast branch prediction executed in Flash (PROGMEM)
inline CropPredictionResult predictCropInternal(float N, float P, float K, float temperature, float humidity, float ph, float rainfall) {
    CropPredictionResult res;
    res.valid = true;
    res.error_message = nullptr;
    int depth = 0;
    if (rainfall <= 30.18011f) {
        res.crop = MODEL_CROP_CLASSES[15];
        res.class_id = 15;
        res.confidence = 1.0000f;
        res.path_depth = 1;
        return res;
    } else {
        if (humidity <= 27.97828f) {
            if (K <= 50.00000f) {
                res.crop = MODEL_CROP_CLASSES[9];
                res.class_id = 9;
                res.confidence = 1.0000f;
                res.path_depth = 3;
                return res;
            } else {
                res.crop = MODEL_CROP_CLASSES[3];
                res.class_id = 3;
                res.confidence = 1.0000f;
                res.path_depth = 3;
                return res;
            }
        } else {
            if (P <= 107.50000f) {
                if (humidity <= 70.64942f) {
                    if (N <= 59.50000f) {
                        if (rainfall <= 82.25465f) {
                            if (P <= 59.50000f) {
                                if (humidity <= 65.01094f) {
                                    if (N <= 45.00000f) {
                                        if (temperature <= 23.60565f) {
                                            res.crop = MODEL_CROP_CLASSES[10];
                                            res.class_id = 10;
                                            res.confidence = 1.0000f;
                                            res.path_depth = 10;
                                            return res;
                                        } else {
                                            if (humidity <= 63.75360f) {
                                                res.crop = MODEL_CROP_CLASSES[13];
                                                res.class_id = 13;
                                                res.confidence = 1.0000f;
                                                res.path_depth = 11;
                                                return res;
                                            } else {
                                                if (N <= 11.00000f) {
                                                    res.crop = MODEL_CROP_CLASSES[13];
                                                    res.class_id = 13;
                                                    res.confidence = 1.0000f;
                                                    res.path_depth = 12;
                                                    return res;
                                                } else {
                                                    res.crop = MODEL_CROP_CLASSES[10];
                                                    res.class_id = 10;
                                                    res.confidence = 1.0000f;
                                                    res.path_depth = 12;
                                                    return res;
                                                }
                                            }
                                        }
                                    } else {
                                        res.crop = MODEL_CROP_CLASSES[2];
                                        res.class_id = 2;
                                        res.confidence = 1.0000f;
                                        res.path_depth = 9;
                                        return res;
                                    }
                                } else {
                                    if (N <= 38.00000f) {
                                        res.crop = MODEL_CROP_CLASSES[10];
                                        res.class_id = 10;
                                        res.confidence = 1.0000f;
                                        res.path_depth = 9;
                                        return res;
                                    } else {
                                        res.crop = MODEL_CROP_CLASSES[2];
                                        res.class_id = 2;
                                        res.confidence = 1.0000f;
                                        res.path_depth = 9;
                                        return res;
                                    }
                                }
                            } else {
                                if (rainfall <= 57.67864f) {
                                    res.crop = MODEL_CROP_CLASSES[10];
                                    res.class_id = 10;
                                    res.confidence = 1.0000f;
                                    res.path_depth = 8;
                                    return res;
                                } else {
                                    if (N <= 14.50000f) {
                                        res.crop = MODEL_CROP_CLASSES[13];
                                        res.class_id = 13;
                                        res.confidence = 1.0000f;
                                        res.path_depth = 9;
                                        return res;
                                    } else {
                                        res.crop = MODEL_CROP_CLASSES[2];
                                        res.class_id = 2;
                                        res.confidence = 1.0000f;
                                        res.path_depth = 9;
                                        return res;
                                    }
                                }
                            }
                        } else {
                            if (P <= 47.50000f) {
                                res.crop = MODEL_CROP_CLASSES[12];
                                res.class_id = 12;
                                res.confidence = 1.0000f;
                                res.path_depth = 7;
                                return res;
                            } else {
                                res.crop = MODEL_CROP_CLASSES[18];
                                res.class_id = 18;
                                res.confidence = 1.0000f;
                                res.path_depth = 7;
                                return res;
                            }
                        }
                    } else {
                        if (rainfall <= 112.45397f) {
                            res.crop = MODEL_CROP_CLASSES[11];
                            res.class_id = 11;
                            res.confidence = 1.0000f;
                            res.path_depth = 6;
                            return res;
                        } else {
                            res.crop = MODEL_CROP_CLASSES[5];
                            res.class_id = 5;
                            res.confidence = 1.0000f;
                            res.path_depth = 6;
                            return res;
                        }
                    }
                } else {
                    if (P <= 32.50000f) {
                        if (rainfall <= 79.96680f) {
                            res.crop = MODEL_CROP_CLASSES[21];
                            res.class_id = 21;
                            res.confidence = 1.0000f;
                            res.path_depth = 6;
                            return res;
                        } else {
                            if (rainfall <= 125.39233f) {
                                if (K <= 25.00000f) {
                                    res.crop = MODEL_CROP_CLASSES[16];
                                    res.class_id = 16;
                                    res.confidence = 1.0000f;
                                    res.path_depth = 8;
                                    return res;
                                } else {
                                    res.crop = MODEL_CROP_CLASSES[19];
                                    res.class_id = 19;
                                    res.confidence = 1.0000f;
                                    res.path_depth = 8;
                                    return res;
                                }
                            } else {
                                res.crop = MODEL_CROP_CLASSES[4];
                                res.class_id = 4;
                                res.confidence = 1.0000f;
                                res.path_depth = 7;
                                return res;
                            }
                        }
                    } else {
                        if (humidity <= 90.01630f) {
                            if (P <= 65.00000f) {
                                if (temperature <= 27.00026f) {
                                    if (N <= 99.50000f) {
                                        if (rainfall <= 199.96228f) {
                                            if (K <= 29.50000f) {
                                                res.crop = MODEL_CROP_CLASSES[11];
                                                res.class_id = 11;
                                                res.confidence = 1.0000f;
                                                res.path_depth = 11;
                                                return res;
                                            } else {
                                                if (ph <= 5.97659f) {
                                                    res.crop = MODEL_CROP_CLASSES[20];
                                                    res.class_id = 20;
                                                    res.confidence = 1.0000f;
                                                    res.path_depth = 12;
                                                    return res;
                                                } else {
                                                    if (temperature <= 22.88876f) {
                                                        res.crop = MODEL_CROP_CLASSES[20];
                                                        res.class_id = 20;
                                                        res.confidence = 1.0000f;
                                                        res.path_depth = 13;
                                                        return res;
                                                    } else {
                                                        if (P <= 36.50000f) {
                                                            if (rainfall <= 180.07455f) {
                                                                res.crop = MODEL_CROP_CLASSES[8];
                                                                res.class_id = 8;
                                                                res.confidence = 1.0000f;
                                                                res.path_depth = 15;
                                                                return res;
                                                            } else {
                                                                res.crop = MODEL_CROP_CLASSES[20];
                                                                res.class_id = 20;
                                                                res.confidence = 1.0000f;
                                                                res.path_depth = 15;
                                                                return res;
                                                            }
                                                        } else {
                                                            if (N <= 92.00000f) {
                                                                res.crop = MODEL_CROP_CLASSES[8];
                                                                res.class_id = 8;
                                                                res.confidence = 1.0000f;
                                                                res.path_depth = 15;
                                                                return res;
                                                            } else {
                                                                if (ph <= 6.60110f) {
                                                                    res.crop = MODEL_CROP_CLASSES[8];
                                                                    res.class_id = 8;
                                                                    res.confidence = 1.0000f;
                                                                    res.path_depth = 16;
                                                                    return res;
                                                                } else {
                                                                    if (K <= 35.50000f) {
                                                                        res.crop = MODEL_CROP_CLASSES[8];
                                                                        res.class_id = 8;
                                                                        res.confidence = 1.0000f;
                                                                        res.path_depth = 17;
                                                                        return res;
                                                                    } else {
                                                                        res.crop = MODEL_CROP_CLASSES[20];
                                                                        res.class_id = 20;
                                                                        res.confidence = 1.0000f;
                                                                        res.path_depth = 17;
                                                                        return res;
                                                                    }
                                                                }
                                                            }
                                                        }
                                                    }
                                                }
                                            }
                                        } else {
                                            res.crop = MODEL_CROP_CLASSES[20];
                                            res.class_id = 20;
                                            res.confidence = 1.0000f;
                                            res.path_depth = 10;
                                            return res;
                                        }
                                    } else {
                                        if (K <= 30.50000f) {
                                            res.crop = MODEL_CROP_CLASSES[6];
                                            res.class_id = 6;
                                            res.confidence = 1.0000f;
                                            res.path_depth = 10;
                                            return res;
                                        } else {
                                            res.crop = MODEL_CROP_CLASSES[8];
                                            res.class_id = 8;
                                            res.confidence = 1.0000f;
                                            res.path_depth = 10;
                                            return res;
                                        }
                                    }
                                } else {
                                    res.crop = MODEL_CROP_CLASSES[14];
                                    res.class_id = 14;
                                    res.confidence = 1.0000f;
                                    res.path_depth = 8;
                                    return res;
                                }
                            } else {
                                res.crop = MODEL_CROP_CLASSES[1];
                                res.class_id = 1;
                                res.confidence = 1.0000f;
                                res.path_depth = 7;
                                return res;
                            }
                        } else {
                            res.crop = MODEL_CROP_CLASSES[17];
                            res.class_id = 17;
                            res.confidence = 1.0000f;
                            res.path_depth = 6;
                            return res;
                        }
                    }
                }
            } else {
                if (rainfall <= 87.46940f) {
                    res.crop = MODEL_CROP_CLASSES[7];
                    res.class_id = 7;
                    res.confidence = 1.0000f;
                    res.path_depth = 4;
                    return res;
                } else {
                    res.crop = MODEL_CROP_CLASSES[0];
                    res.class_id = 0;
                    res.confidence = 1.0000f;
                    res.path_depth = 4;
                    return res;
                }
            }
        }
    }
}

// Validate inputs and run inference
inline CropPredictionResult predictCrop(float N, float P, float K, float temperature, float humidity, float ph, float rainfall, String& warningOut) {
    CropPredictionResult res;
    res.valid = false;
    res.confidence = 0.0f;
    res.crop = "Unknown";
    res.class_id = -1;
    res.path_depth = 0;
    res.error_message = nullptr;
    warningOut = "";

    // Check NaN or Infinite values
    if (isnan(N) || isnan(P) || isnan(K) || isnan(temperature) || isnan(humidity) || isnan(ph) || isnan(rainfall)) {
        res.error_message = "Missing or NaN feature value encountered.";
        return res;
    }
    
    // Out-of-bounds warning check (does not reject, but adds advisory warning)
    float vals[7] = { N, P, K, temperature, humidity, ph, rainfall };
    for (int i = 0; i < 7; i++) {
        if (vals[i] < MODEL_LIMITS[i].min_val || vals[i] > MODEL_LIMITS[i].max_val) {
            if (warningOut.length() > 0) warningOut += "; ";
#ifdef ARDUINO
            warningOut += String(MODEL_LIMITS[i].name) + " (" + String(vals[i], 1) + ") is outside range [" + 
                          String(MODEL_LIMITS[i].min_val, 1) + "-" + String(MODEL_LIMITS[i].max_val, 1) + "]";
#else
            warningOut += std::string(MODEL_LIMITS[i].name) + " is outside training range";
#endif
        }
    }

    res = predictCropInternal(N, P, K, temperature, humidity, ph, rainfall);
    res.valid = true;
    return res;
}

#endif // CROP_MODEL_H
