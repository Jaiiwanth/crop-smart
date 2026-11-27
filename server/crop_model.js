// ================================================================
// CROP SMART - JavaScript Embedded Decision Tree Inference Engine
// Auto-generated from Scikit-Learn DecisionTreeClassifier
// ================================================================

const MODEL_NAME = "CROP-SMART-CropDecisionTree-v2.0";
const MODEL_VERSION = "2.0.1";
const CROP_CLASSES = ["apple", "banana", "blackgram", "chickpea", "coconut", "coffee", "cotton", "grapes", "jute", "kidneybeans", "lentil", "maize", "mango", "mothbeans", "mungbean", "muskmelon", "orange", "papaya", "pigeonpeas", "pomegranate", "rice", "watermelon"];
const FEATURE_NAMES = ["N", "P", "K", "temperature", "humidity", "ph", "rainfall"];

const MODEL_LIMITS = {
  "N": {
    "min": 0.0,
    "max": 140.0,
    "unit": "kg/ha"
  },
  "P": {
    "min": 5.0,
    "max": 145.0,
    "unit": "kg/ha"
  },
  "K": {
    "min": 5.0,
    "max": 205.0,
    "unit": "kg/ha"
  },
  "temperature": {
    "min": 8.83,
    "max": 43.68,
    "unit": "\u00b0C"
  },
  "humidity": {
    "min": 14.26,
    "max": 99.98,
    "unit": "%"
  },
  "ph": {
    "min": 3.5,
    "max": 9.94,
    "unit": "pH"
  },
  "rainfall": {
    "min": 20.21,
    "max": 298.56,
    "unit": "mm"
  }
};

function predictCropInternal(N, P, K, temperature, humidity, ph, rainfall) {
    if (rainfall <= 30.18011) {
        return {
            crop: CROP_CLASSES[15],
            class_id: 15,
            confidence: 1.0000,
            path_depth: 1
        };
    } else {
        if (humidity <= 27.97828) {
            if (K <= 50.00000) {
                return {
                    crop: CROP_CLASSES[9],
                    class_id: 9,
                    confidence: 1.0000,
                    path_depth: 3
                };
            } else {
                return {
                    crop: CROP_CLASSES[3],
                    class_id: 3,
                    confidence: 1.0000,
                    path_depth: 3
                };
            }
        } else {
            if (P <= 107.50000) {
                if (humidity <= 70.64942) {
                    if (N <= 59.50000) {
                        if (rainfall <= 82.25465) {
                            if (P <= 59.50000) {
                                if (humidity <= 65.01094) {
                                    if (N <= 45.00000) {
                                        if (temperature <= 23.60565) {
                                            return {
                                                crop: CROP_CLASSES[10],
                                                class_id: 10,
                                                confidence: 1.0000,
                                                path_depth: 10
                                            };
                                        } else {
                                            if (humidity <= 63.75360) {
                                                return {
                                                    crop: CROP_CLASSES[13],
                                                    class_id: 13,
                                                    confidence: 1.0000,
                                                    path_depth: 11
                                                };
                                            } else {
                                                if (N <= 11.00000) {
                                                    return {
                                                        crop: CROP_CLASSES[13],
                                                        class_id: 13,
                                                        confidence: 1.0000,
                                                        path_depth: 12
                                                    };
                                                } else {
                                                    return {
                                                        crop: CROP_CLASSES[10],
                                                        class_id: 10,
                                                        confidence: 1.0000,
                                                        path_depth: 12
                                                    };
                                                }
                                            }
                                        }
                                    } else {
                                        return {
                                            crop: CROP_CLASSES[2],
                                            class_id: 2,
                                            confidence: 1.0000,
                                            path_depth: 9
                                        };
                                    }
                                } else {
                                    if (N <= 38.00000) {
                                        return {
                                            crop: CROP_CLASSES[10],
                                            class_id: 10,
                                            confidence: 1.0000,
                                            path_depth: 9
                                        };
                                    } else {
                                        return {
                                            crop: CROP_CLASSES[2],
                                            class_id: 2,
                                            confidence: 1.0000,
                                            path_depth: 9
                                        };
                                    }
                                }
                            } else {
                                if (rainfall <= 57.67864) {
                                    return {
                                        crop: CROP_CLASSES[10],
                                        class_id: 10,
                                        confidence: 1.0000,
                                        path_depth: 8
                                    };
                                } else {
                                    if (N <= 14.50000) {
                                        return {
                                            crop: CROP_CLASSES[13],
                                            class_id: 13,
                                            confidence: 1.0000,
                                            path_depth: 9
                                        };
                                    } else {
                                        return {
                                            crop: CROP_CLASSES[2],
                                            class_id: 2,
                                            confidence: 1.0000,
                                            path_depth: 9
                                        };
                                    }
                                }
                            }
                        } else {
                            if (P <= 47.50000) {
                                return {
                                    crop: CROP_CLASSES[12],
                                    class_id: 12,
                                    confidence: 1.0000,
                                    path_depth: 7
                                };
                            } else {
                                return {
                                    crop: CROP_CLASSES[18],
                                    class_id: 18,
                                    confidence: 1.0000,
                                    path_depth: 7
                                };
                            }
                        }
                    } else {
                        if (rainfall <= 112.45397) {
                            return {
                                crop: CROP_CLASSES[11],
                                class_id: 11,
                                confidence: 1.0000,
                                path_depth: 6
                            };
                        } else {
                            return {
                                crop: CROP_CLASSES[5],
                                class_id: 5,
                                confidence: 1.0000,
                                path_depth: 6
                            };
                        }
                    }
                } else {
                    if (P <= 32.50000) {
                        if (rainfall <= 79.96680) {
                            return {
                                crop: CROP_CLASSES[21],
                                class_id: 21,
                                confidence: 1.0000,
                                path_depth: 6
                            };
                        } else {
                            if (rainfall <= 125.39233) {
                                if (K <= 25.00000) {
                                    return {
                                        crop: CROP_CLASSES[16],
                                        class_id: 16,
                                        confidence: 1.0000,
                                        path_depth: 8
                                    };
                                } else {
                                    return {
                                        crop: CROP_CLASSES[19],
                                        class_id: 19,
                                        confidence: 1.0000,
                                        path_depth: 8
                                    };
                                }
                            } else {
                                return {
                                    crop: CROP_CLASSES[4],
                                    class_id: 4,
                                    confidence: 1.0000,
                                    path_depth: 7
                                };
                            }
                        }
                    } else {
                        if (humidity <= 90.01630) {
                            if (P <= 65.00000) {
                                if (temperature <= 27.00026) {
                                    if (N <= 99.50000) {
                                        if (rainfall <= 199.96228) {
                                            if (K <= 29.50000) {
                                                return {
                                                    crop: CROP_CLASSES[11],
                                                    class_id: 11,
                                                    confidence: 1.0000,
                                                    path_depth: 11
                                                };
                                            } else {
                                                if (ph <= 5.97659) {
                                                    return {
                                                        crop: CROP_CLASSES[20],
                                                        class_id: 20,
                                                        confidence: 1.0000,
                                                        path_depth: 12
                                                    };
                                                } else {
                                                    if (temperature <= 22.88876) {
                                                        return {
                                                            crop: CROP_CLASSES[20],
                                                            class_id: 20,
                                                            confidence: 1.0000,
                                                            path_depth: 13
                                                        };
                                                    } else {
                                                        if (P <= 36.50000) {
                                                            if (rainfall <= 180.07455) {
                                                                return {
                                                                    crop: CROP_CLASSES[8],
                                                                    class_id: 8,
                                                                    confidence: 1.0000,
                                                                    path_depth: 15
                                                                };
                                                            } else {
                                                                return {
                                                                    crop: CROP_CLASSES[20],
                                                                    class_id: 20,
                                                                    confidence: 1.0000,
                                                                    path_depth: 15
                                                                };
                                                            }
                                                        } else {
                                                            if (N <= 92.00000) {
                                                                return {
                                                                    crop: CROP_CLASSES[8],
                                                                    class_id: 8,
                                                                    confidence: 1.0000,
                                                                    path_depth: 15
                                                                };
                                                            } else {
                                                                if (ph <= 6.60110) {
                                                                    return {
                                                                        crop: CROP_CLASSES[8],
                                                                        class_id: 8,
                                                                        confidence: 1.0000,
                                                                        path_depth: 16
                                                                    };
                                                                } else {
                                                                    if (K <= 35.50000) {
                                                                        return {
                                                                            crop: CROP_CLASSES[8],
                                                                            class_id: 8,
                                                                            confidence: 1.0000,
                                                                            path_depth: 17
                                                                        };
                                                                    } else {
                                                                        return {
                                                                            crop: CROP_CLASSES[20],
                                                                            class_id: 20,
                                                                            confidence: 1.0000,
                                                                            path_depth: 17
                                                                        };
                                                                    }
                                                                }
                                                            }
                                                        }
                                                    }
                                                }
                                            }
                                        } else {
                                            return {
                                                crop: CROP_CLASSES[20],
                                                class_id: 20,
                                                confidence: 1.0000,
                                                path_depth: 10
                                            };
                                        }
                                    } else {
                                        if (K <= 30.50000) {
                                            return {
                                                crop: CROP_CLASSES[6],
                                                class_id: 6,
                                                confidence: 1.0000,
                                                path_depth: 10
                                            };
                                        } else {
                                            return {
                                                crop: CROP_CLASSES[8],
                                                class_id: 8,
                                                confidence: 1.0000,
                                                path_depth: 10
                                            };
                                        }
                                    }
                                } else {
                                    return {
                                        crop: CROP_CLASSES[14],
                                        class_id: 14,
                                        confidence: 1.0000,
                                        path_depth: 8
                                    };
                                }
                            } else {
                                return {
                                    crop: CROP_CLASSES[1],
                                    class_id: 1,
                                    confidence: 1.0000,
                                    path_depth: 7
                                };
                            }
                        } else {
                            return {
                                crop: CROP_CLASSES[17],
                                class_id: 17,
                                confidence: 1.0000,
                                path_depth: 6
                            };
                        }
                    }
                }
            } else {
                if (rainfall <= 87.46940) {
                    return {
                        crop: CROP_CLASSES[7],
                        class_id: 7,
                        confidence: 1.0000,
                        path_depth: 4
                    };
                } else {
                    return {
                        crop: CROP_CLASSES[0],
                        class_id: 0,
                        confidence: 1.0000,
                        path_depth: 4
                    };
                }
            }
        }
    }
}

function predictCrop(N, P, K, temperature, humidity, ph, rainfall) {
    const vals = { N, P, K, temperature, humidity, ph, rainfall };
    const missing = [];
    const warnings = [];

    for (const [key, val] of Object.entries(vals)) {
        if (val === undefined || val === null || isNaN(val)) {
            missing.push(key);
        } else {
            const lim = MODEL_LIMITS[key];
            if (lim && (val < lim.min || val > lim.max)) {
                warnings.push(`${key} (${val} ${lim.unit}) is outside dataset bounds [${lim.min} - ${lim.max}]`);
            }
        }
    }

    if (missing.length > 0) {
        return {
            success: false,
            status: "error",
            error: "Missing required feature inputs: " + missing.join(", "),
            missing_inputs: missing,
            inputs_validated: false
        };
    }

    const raw = predictCropInternal(N, P, K, temperature, humidity, ph, rainfall);
    return {
        success: true,
        status: warnings.length > 0 ? "warning" : "ok",
        predicted_crop: raw.crop,
        prediction_score: raw.confidence,
        score_type: "decision_tree_leaf_purity",
        model_name: MODEL_NAME,
        model_version: MODEL_VERSION,
        path_depth: raw.path_depth,
        inputs_validated: true,
        warnings: warnings,
        features: vals,
        disclaimer: "Dataset-based recommendations are statistical guidelines based on 2,200 agricultural records and not an absolute agronomic yield guarantee."
    };
}

module.exports = {
    MODEL_NAME,
    MODEL_VERSION,
    CROP_CLASSES,
    FEATURE_NAMES,
    MODEL_LIMITS,
    predictCrop
};
