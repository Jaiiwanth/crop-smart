#!/usr/bin/env python3
"""
CROP SMART — Crop Recommendation Machine Learning Pipeline
Trains, evaluates, and exports lightweight ML models for ESP32 embedded inference.
"""

import os
import json
import numpy as np
import pandas as pd
from sklearn.model_selection import train_test_split, StratifiedKFold, cross_val_score
from sklearn.tree import DecisionTreeClassifier, export_text
from sklearn.ensemble import RandomForestClassifier, ExtraTreesClassifier
from sklearn.naive_bayes import GaussianNB
from sklearn.metrics import (
    accuracy_score,
    precision_score,
    recall_score,
    f1_score,
    confusion_matrix,
    classification_report
)

DATA_PATH = os.path.join(os.path.dirname(__file__), '../data/Crop_recommendation.csv')
OUTPUT_DIR = os.path.join(os.path.dirname(__file__), 'output')
os.makedirs(OUTPUT_DIR, exist_ok=True)

def load_and_explore():
    print("=" * 70)
    print("PHASE 1: DATASET INSPECTION & EXPLORATION")
    print("=" * 70)
    df = pd.read_csv(DATA_PATH)
    print(f"Dataset shape: {df.shape[0]} rows, {df.shape[1]} columns")
    print("\nColumns:", list(df.columns))
    print("\nNull values check:")
    print(df.isnull().sum())
    print("\nData summary statistics:")
    print(df.describe().round(2).to_string())
    
    classes = sorted(df['label'].unique().tolist())
    print(f"\nUnique crop classes ({len(classes)} total):")
    print(", ".join(classes))
    print(f"Samples per class:\n{df['label'].value_counts().to_string()}")
    
    # Check feature ranges for firmware validation
    feature_ranges = {}
    for col in ['N', 'P', 'K', 'temperature', 'humidity', 'ph', 'rainfall']:
        feature_ranges[col] = {
            "min": float(df[col].min()),
            "max": float(df[col].max()),
            "mean": float(df[col].mean()),
            "std": float(df[col].std())
        }
    
    return df, classes, feature_ranges

def evaluate_models(df, classes):
    print("\n" + "=" * 70)
    print("PHASE 2: MODEL TRAINING & COMPARATIVE EVALUATION")
    print("=" * 70)
    
    feature_cols = ['N', 'P', 'K', 'temperature', 'humidity', 'ph', 'rainfall']
    X = df[feature_cols].values
    y = df['label'].values
    
    # Stratified 80/20 train/test split (avoid data leakage)
    X_train, X_test, y_train, y_test = train_test_split(
        X, y, test_size=0.20, random_state=42, stratify=y
    )
    print(f"Training samples: {len(X_train)} | Test samples: {len(X_test)}")
    
    candidate_models = {
        "DecisionTree_Full": DecisionTreeClassifier(random_state=42),
        "DecisionTree_Depth8": DecisionTreeClassifier(max_depth=8, random_state=42),
        "DecisionTree_Depth10": DecisionTreeClassifier(max_depth=10, random_state=42),
        "DecisionTree_Depth12": DecisionTreeClassifier(max_depth=12, random_state=42),
        "RandomForest_10Trees": RandomForestClassifier(n_estimators=10, max_depth=10, random_state=42),
        "RandomForest_20Trees": RandomForestClassifier(n_estimators=20, max_depth=12, random_state=42),
        "ExtraTrees_10Trees": ExtraTreesClassifier(n_estimators=10, max_depth=10, random_state=42),
        "GaussianNB_Baseline": GaussianNB()
    }
    
    results = {}
    skf = StratifiedKFold(n_splits=5, shuffle=True, random_state=42)
    
    for name, model in candidate_models.items():
        # Cross validation on training data
        cv_scores = cross_val_score(model, X_train, y_train, cv=skf, scoring='accuracy')
        
        # Fit on training set
        model.fit(X_train, y_train)
        y_pred = model.predict(X_test)
        
        acc = accuracy_score(y_test, y_pred)
        prec_macro = precision_score(y_test, y_pred, average='macro', zero_division=0)
        rec_macro = recall_score(y_test, y_pred, average='macro', zero_division=0)
        f1_macro = f1_score(y_test, y_pred, average='macro', zero_division=0)
        
        # Calculate model complexity
        if hasattr(model, 'tree_'):
            node_count = model.tree_.node_count
            max_depth = model.tree_.max_depth
            model_size_est_bytes = node_count * 16  # Est struct size in C
        elif hasattr(model, 'estimators_'):
            node_count = sum(t.tree_.node_count for t in model.estimators_)
            max_depth = max(t.tree_.max_depth for t in model.estimators_)
            model_size_est_bytes = node_count * 16
        else:
            node_count = len(classes) * len(feature_cols) * 2  # Mean & var
            max_depth = 1
            model_size_est_bytes = node_count * 4
            
        results[name] = {
            "model_obj": model,
            "cv_accuracy_mean": float(cv_scores.mean()),
            "cv_accuracy_std": float(cv_scores.std()),
            "test_accuracy": float(acc),
            "precision_macro": float(prec_macro),
            "recall_macro": float(rec_macro),
            "f1_macro": float(f1_macro),
            "node_count": int(node_count),
            "max_depth": int(max_depth),
            "size_bytes_est": int(model_size_est_bytes),
            "y_pred": y_pred
        }
        
        print(f"Model: {name:<22} | CV Acc: {cv_scores.mean():.4f} +/- {cv_scores.std():.4f} | "
              f"Test Acc: {acc:.4f} | F1: {f1_macro:.4f} | Nodes: {node_count:<4} | Est Size: {model_size_est_bytes} B")
              
    return results, X_train, X_test, y_train, y_test, feature_cols

def generate_c_inference(tree_model, feature_cols, classes):
    """
    Generate optimized C/C++ inference code for a Decision Tree.
    Produces both a fast branch-based function and a node traversal function.
    """
    tree = tree_model.tree_
    class_map = {c: i for i, c in enumerate(classes)}
    
    # Recursive C generator
    lines = []
    lines.append("// ================================================================")
    lines.append("// CROP SMART — Embedded Decision Tree Inference Code")
    lines.append("// Auto-generated from Scikit-Learn DecisionTreeClassifier")
    lines.append(f"// Classes: {len(classes)} | Features: {len(feature_cols)} | Nodes: {tree.node_count}")
    lines.append("// ================================================================\n")
    lines.append('#ifndef CROP_MODEL_H')
    lines.append('#define CROP_MODEL_H\n')
    lines.append('#include <cmath>\n')
    lines.append('#ifdef ARDUINO')
    lines.append('#include <Arduino.h>')
    lines.append('#else')
    lines.append('#include <string>')
    lines.append('typedef std::string String;')
    lines.append('#endif\n')
    lines.append('using std::isnan;\n')
    
    lines.append(f'#define MODEL_NAME "CROP-SMART-CropDecisionTree-v2.0"')
    lines.append(f'#define MODEL_VERSION "2.0.1"')
    lines.append(f'#define MODEL_NUM_CLASSES {len(classes)}')
    lines.append(f'#define MODEL_NUM_FEATURES {len(feature_cols)}')
    lines.append(f'#define MODEL_TOTAL_NODES {tree.node_count}')
    lines.append(f'#define MODEL_MAX_DEPTH {tree.max_depth}\n')
    
    # Feature names array
    lines.append('static const char* const MODEL_FEATURE_NAMES[MODEL_NUM_FEATURES] = {')
    for f in feature_cols:
        lines.append(f'    "{f}",')
    lines.append('};\n')
    
    # Crop classes array
    lines.append('static const char* const MODEL_CROP_CLASSES[MODEL_NUM_CLASSES] = {')
    for c in classes:
        lines.append(f'    "{c}",')
    lines.append('};\n')
    
    # Struct for prediction result
    lines.append('struct CropPredictionResult {')
    lines.append('    const char* crop;')
    lines.append('    int class_id;')
    lines.append('    float confidence;')
    lines.append('    int path_depth;')
    lines.append('    bool valid;')
    lines.append('    const char* error_message;')
    lines.append('};\n')
    
    # Feature range validation constants
    lines.append('// Supported feature validation ranges (derived from training dataset)')
    lines.append('struct FeatureLimit { float min_val; float max_val; const char* name; const char* unit; };')
    lines.append('static const FeatureLimit MODEL_LIMITS[MODEL_NUM_FEATURES] = {')
    
    df = pd.read_csv(DATA_PATH)
    for col in feature_cols:
        min_v = float(df[col].min())
        max_v = float(df[col].max())
        unit = "kg/ha" if col in ['N','P','K'] else ("°C" if col == "temperature" else ("%" if col == "humidity" else ("pH" if col == "ph" else "mm")))
        lines.append(f'    {{ {min_v:.2f}f, {max_v:.2f}f, "{col}", "{unit}" }},')
    lines.append('};\n')
    
    # Generate branch code
    lines.append('// Hardened fast branch prediction executed in Flash (PROGMEM)')
    lines.append('inline CropPredictionResult predictCropInternal(float N, float P, float K, float temperature, float humidity, float ph, float rainfall) {')
    lines.append('    CropPredictionResult res;')
    lines.append('    res.valid = true;')
    lines.append('    res.error_message = nullptr;')
    lines.append('    int depth = 0;')
    
    def recurse(node_id, depth):
        indent = "    " * (depth + 1)
        if tree.children_left[node_id] != tree.children_right[node_id]:
            # Internal node
            feat_idx = tree.feature[node_id]
            feat_name = feature_cols[feat_idx]
            threshold = tree.threshold[node_id]
            left_child = tree.children_left[node_id]
            right_child = tree.children_right[node_id]
            
            lines.append(f"{indent}if ({feat_name} <= {threshold:.5f}f) {{")
            recurse(left_child, depth + 1)
            lines.append(f"{indent}}} else {{")
            recurse(right_child, depth + 1)
            lines.append(f"{indent}}}")
        else:
            # Leaf node
            val_counts = tree.value[node_id][0]
            class_idx = int(np.argmax(val_counts))
            total_samples = float(np.sum(val_counts))
            conf = float(val_counts[class_idx] / total_samples) if total_samples > 0 else 1.0
            crop_name = classes[class_idx]
            
            lines.append(f"{indent}res.crop = MODEL_CROP_CLASSES[{class_idx}];")
            lines.append(f"{indent}res.class_id = {class_idx};")
            lines.append(f"{indent}res.confidence = {conf:.4f}f;")
            lines.append(f"{indent}res.path_depth = {depth};")
            lines.append(f"{indent}return res;")
            
    recurse(0, 0)
    lines.append('}\n')
    
    # Feature validation & wrapper function
    lines.append('''// Validate inputs and run inference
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
''')

    header_code = "\n".join(lines)
    return header_code

def generate_js_inference(tree_model, feature_cols, classes):
    """
    Generate optimized JavaScript inference code for the Decision Tree.
    Runs identically in Node.js mock server and frontend tests.
    """
    tree = tree_model.tree_
    lines = []
    lines.append("// ================================================================")
    lines.append("// CROP SMART — JavaScript Embedded Decision Tree Inference Engine")
    lines.append("// Auto-generated from Scikit-Learn DecisionTreeClassifier")
    lines.append("// ================================================================\n")
    lines.append('const MODEL_NAME = "CROP-SMART-CropDecisionTree-v2.0";')
    lines.append('const MODEL_VERSION = "2.0.1";')
    lines.append(f'const CROP_CLASSES = {json.dumps(classes)};')
    lines.append(f'const FEATURE_NAMES = {json.dumps(feature_cols)};\n')
    
    df = pd.read_csv(DATA_PATH)
    limits = {}
    for col in feature_cols:
        unit = "kg/ha" if col in ['N','P','K'] else ("°C" if col == "temperature" else ("%" if col == "humidity" else ("pH" if col == "ph" else "mm")))
        limits[col] = {
            "min": round(float(df[col].min()), 2),
            "max": round(float(df[col].max()), 2),
            "unit": unit
        }
    lines.append(f'const MODEL_LIMITS = {json.dumps(limits, indent=2)};\n')
    
    lines.append('function predictCropInternal(N, P, K, temperature, humidity, ph, rainfall) {')
    
    def recurse_js(node_id, depth):
        indent = "    " * (depth + 1)
        if tree.children_left[node_id] != tree.children_right[node_id]:
            feat_idx = tree.feature[node_id]
            feat_name = feature_cols[feat_idx]
            threshold = tree.threshold[node_id]
            left_child = tree.children_left[node_id]
            right_child = tree.children_right[node_id]
            
            lines.append(f"{indent}if ({feat_name} <= {threshold:.5f}) {{")
            recurse_js(left_child, depth + 1)
            lines.append(f"{indent}}} else {{")
            recurse_js(right_child, depth + 1)
            lines.append(f"{indent}}}")
        else:
            val_counts = tree.value[node_id][0]
            class_idx = int(np.argmax(val_counts))
            total_samples = float(np.sum(val_counts))
            conf = float(val_counts[class_idx] / total_samples) if total_samples > 0 else 1.0
            
            lines.append(f"{indent}return {{")
            lines.append(f"{indent}    crop: CROP_CLASSES[{class_idx}],")
            lines.append(f"{indent}    class_id: {class_idx},")
            lines.append(f"{indent}    confidence: {conf:.4f},")
            lines.append(f"{indent}    path_depth: {depth}")
            lines.append(f"{indent}}};")
            
    recurse_js(0, 0)
    lines.append('}\n')
    
    lines.append('''function predictCrop(N, P, K, temperature, humidity, ph, rainfall) {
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
            error: "Missing required feature inputs: " + missing.join(", "),
            missing_inputs: missing,
            inputs_validated: false
        };
    }

    const raw = predictCropInternal(N, P, K, temperature, humidity, ph, rainfall);
    return {
        success: true,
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
''')

    return "\n".join(lines)

def main():
    df, classes, feature_ranges = load_and_explore()
    results, X_train, X_test, y_train, y_test, feature_cols = evaluate_models(df, classes)
    
    # Compare Decision Tree Depth 10 vs Full vs Random Forest
    best_dt = results["DecisionTree_Depth10"]["model_obj"]
    best_dt_results = results["DecisionTree_Depth10"]
    full_dt = results["DecisionTree_Full"]["model_obj"]
    full_dt_results = results["DecisionTree_Full"]
    
    print("\n" + "=" * 70)
    print("PHASE 3: DETAILED REPORT ON SELECTED EMBEDDED MODEL")
    print("=" * 70)
    
    # Test evaluation metrics
    y_pred_dt10 = best_dt.predict(X_test)
    y_pred_full = full_dt.predict(X_test)
    
    print("\nClassification Report (Decision Tree Depth 10):")
    clf_rep_dt10 = classification_report(y_test, y_pred_dt10, target_names=classes, digits=4, output_dict=True)
    print(classification_report(y_test, y_pred_dt10, target_names=classes, digits=4))
    
    print("\nClassification Report (Decision Tree Full):")
    clf_rep_full = classification_report(y_test, y_pred_full, target_names=classes, digits=4, output_dict=True)
    print(classification_report(y_test, y_pred_full, target_names=classes, digits=4))
    
    cm_dt10 = confusion_matrix(y_test, y_pred_dt10, labels=classes)
    cm_full = confusion_matrix(y_test, y_pred_full, labels=classes)
    
    # Save metrics JSON for dashboard display
    metrics_export = {
        "model_name": "Decision Tree Classifier",
        "model_version": "2.0.1",
        "deployment_type": "Direct C/C++ Embedded Flash",
        "features": feature_cols,
        "classes": classes,
        "num_classes": len(classes),
        "num_features": len(feature_cols),
        "train_samples": len(X_train),
        "test_samples": len(X_test),
        "feature_ranges": feature_ranges,
        "evaluation": {
            "dt_depth10": {
                "test_accuracy": best_dt_results["test_accuracy"],
                "cv_accuracy_mean": best_dt_results["cv_accuracy_mean"],
                "cv_accuracy_std": best_dt_results["cv_accuracy_std"],
                "precision_macro": best_dt_results["precision_macro"],
                "recall_macro": best_dt_results["recall_macro"],
                "f1_macro": best_dt_results["f1_macro"],
                "node_count": best_dt_results["node_count"],
                "max_depth": best_dt_results["max_depth"],
                "size_bytes_est": best_dt_results["size_bytes_est"],
                "classification_report": clf_rep_dt10
            },
            "dt_full": {
                "test_accuracy": full_dt_results["test_accuracy"],
                "cv_accuracy_mean": full_dt_results["cv_accuracy_mean"],
                "cv_accuracy_std": full_dt_results["cv_accuracy_std"],
                "precision_macro": full_dt_results["precision_macro"],
                "recall_macro": full_dt_results["recall_macro"],
                "f1_macro": full_dt_results["f1_macro"],
                "node_count": full_dt_results["node_count"],
                "max_depth": full_dt_results["max_depth"],
                "size_bytes_est": full_dt_results["size_bytes_est"],
                "classification_report": clf_rep_full
            },
            "rf_10trees": {
                "test_accuracy": results["RandomForest_10Trees"]["test_accuracy"],
                "cv_accuracy_mean": results["RandomForest_10Trees"]["cv_accuracy_mean"],
                "f1_macro": results["RandomForest_10Trees"]["f1_macro"],
                "node_count": results["RandomForest_10Trees"]["node_count"],
                "size_bytes_est": results["RandomForest_10Trees"]["size_bytes_est"]
            }
        },
        "confusion_matrix_classes": classes,
        "confusion_matrix": cm_full.tolist()
    }
    
    with open(os.path.join(OUTPUT_DIR, 'model_metrics.json'), 'w') as f:
        json.dump(metrics_export, f, indent=2)
    print(f"Metrics saved to {os.path.join(OUTPUT_DIR, 'model_metrics.json')}")
    
    # Generate C header
    header_content = generate_c_inference(full_dt, feature_cols, classes)
    c_header_path = os.path.join(OUTPUT_DIR, 'crop_model.h')
    with open(c_header_path, 'w') as f:
        f.write(header_content)
    print(f"Embedded C header saved to {c_header_path}")
    
    # Generate JS inference engine for Node.js server
    js_content = generate_js_inference(full_dt, feature_cols, classes)
    js_path = os.path.join(os.path.dirname(__file__), '../server/crop_model.js')
    with open(js_path, 'w') as f:
        f.write(js_content)
    print(f"JavaScript inference engine saved to {js_path}")

if __name__ == '__main__':
    main()

