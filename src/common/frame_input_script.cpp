#include "common/frame_input_script.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <fstream>
#include <limits>
#include <sstream>
#include <unordered_map>
#include <utility>

namespace azahar360 {
namespace {

std::string Trim(std::string value) {
    const auto not_space = [](unsigned char ch) {
        return std::isspace(ch) == 0;
    };
    value.erase(value.begin(),
                std::find_if(value.begin(), value.end(), not_space));
    value.erase(std::find_if(value.rbegin(), value.rend(), not_space).base(),
                value.end());
    return value;
}

bool ParseUint64(const std::string& text, std::uint64_t& value) {
    if (text.empty() ||
        !std::all_of(text.begin(), text.end(),
                     [](unsigned char ch) { return std::isdigit(ch) != 0; })) {
        return false;
    }
    std::size_t consumed = 0;
    try {
        value = std::stoull(text, &consumed);
    } catch (...) {
        return false;
    }
    return consumed == text.size();
}

bool ParseFloat(const std::string& text, float& value) {
    std::size_t consumed = 0;
    try {
        const double parsed = std::stod(text, &consumed);
        if (consumed != text.size() || !std::isfinite(parsed) ||
            parsed < -1.0 || parsed > 1.0) {
            return false;
        }
        value = static_cast<float>(parsed);
        return true;
    } catch (...) {
        return false;
    }
}

std::uint32_t ButtonBit(const std::string& name) {
    static const std::unordered_map<std::string, std::uint32_t> buttons{
        {"a", 1U << 0},           {"b", 1U << 1},
        {"x", 1U << 2},           {"y", 1U << 3},
        {"left_bumper", 1U << 4}, {"right_bumper", 1U << 5},
        {"start", 1U << 6},       {"select", 1U << 7},
        {"touch_button", 1U << 8}, {"dpad_up", 1U << 9},
        {"dpad_down", 1U << 10},  {"dpad_left", 1U << 11},
        {"dpad_right", 1U << 12},
    };
    const auto found = buttons.find(name);
    return found == buttons.end() ? 0U : found->second;
}

void ApplyButton(std::uint32_t bit, PadState& pad) noexcept {
    switch (bit) {
    case 1U << 0: pad.a = true; break;
    case 1U << 1: pad.b = true; break;
    case 1U << 2: pad.x = true; break;
    case 1U << 3: pad.y = true; break;
    case 1U << 4: pad.left_bumper = true; break;
    case 1U << 5: pad.right_bumper = true; break;
    case 1U << 6: pad.start = true; break;
    case 1U << 7: pad.select = true; break;
    case 1U << 8: pad.touch_button = true; break;
    case 1U << 9: pad.dpad_up = true; break;
    case 1U << 10: pad.dpad_down = true; break;
    case 1U << 11: pad.dpad_left = true; break;
    case 1U << 12: pad.dpad_right = true; break;
    default: break;
    }
}

std::string LineError(std::size_t line, const std::string& message) {
    return "line " + std::to_string(line) + ": " + message;
}

} // namespace

bool FrameInputScript::Parse(const std::string& text, std::string& error) {
    spans_.clear();
    captures_.clear();
    stop_frame_.reset();
    std::istringstream input(text);
    std::string line;
    std::size_t line_number = 0;

    while (std::getline(input, line)) {
        ++line_number;
        const auto comment = line.find('#');
        if (comment != std::string::npos) {
            line.erase(comment);
        }
        line = Trim(std::move(line));
        if (line.empty()) {
            continue;
        }
        std::istringstream fields(line);
        std::string kind;
        fields >> kind;
        if (kind == "hold") {
            std::string names;
            std::string start_text;
            std::string frames_text;
            std::string extra;
            if (!(fields >> names >> start_text >> frames_text) ||
                (fields >> extra)) {
                error = LineError(line_number,
                                  "expected hold <buttons> <start> <frames>");
                return false;
            }
            Span span;
            span.kind = Span::Kind::buttons;
            span.source = "hold " + names + " " + start_text + " " +
                          frames_text;
            std::size_t begin = 0;
            while (begin <= names.size()) {
                const auto comma = names.find(',', begin);
                const auto name = names.substr(
                    begin, comma == std::string::npos ? std::string::npos
                                                      : comma - begin);
                const auto bit = ButtonBit(name);
                if (bit == 0 || (span.buttons & bit) != 0) {
                    error = LineError(line_number,
                                      "unknown or duplicate button: " + name);
                    return false;
                }
                span.buttons |= bit;
                if (comma == std::string::npos) {
                    break;
                }
                begin = comma + 1;
            }
            if (!ParseUint64(start_text, span.start) ||
                !ParseUint64(frames_text, span.frames) || span.frames == 0 ||
                span.start > std::numeric_limits<std::uint64_t>::max() -
                                 span.frames) {
                error = LineError(line_number,
                                  "invalid non-negative frame range");
                return false;
            }
            spans_.push_back(std::move(span));
        } else if (kind == "axis") {
            std::string stick;
            std::string x_text;
            std::string y_text;
            std::string start_text;
            std::string frames_text;
            std::string extra;
            if (!(fields >> stick >> x_text >> y_text >> start_text >>
                  frames_text) ||
                (fields >> extra) || stick != "left") {
                error = LineError(
                    line_number,
                    "expected axis left <x> <y> <start> <frames>");
                return false;
            }
            Span span;
            span.kind = Span::Kind::left_axis;
            span.source = "axis left " + x_text + " " + y_text + " " +
                          start_text + " " + frames_text;
            if (!ParseFloat(x_text, span.x) || !ParseFloat(y_text, span.y) ||
                !ParseUint64(start_text, span.start) ||
                !ParseUint64(frames_text, span.frames) || span.frames == 0 ||
                span.start > std::numeric_limits<std::uint64_t>::max() -
                                 span.frames) {
                error = LineError(
                    line_number,
                    "axis values must be finite -1..1 and frames non-zero");
                return false;
            }
            spans_.push_back(std::move(span));
        } else if (kind == "capture") {
            Capture capture;
            std::string frame_text;
            std::string extra;
            if (!(fields >> capture.label >> frame_text) || (fields >> extra) ||
                !ParseUint64(frame_text, capture.frame) ||
                capture.label.empty() ||
                !std::all_of(capture.label.begin(), capture.label.end(),
                             [](unsigned char ch) {
                                 return std::isalnum(ch) != 0 || ch == '.' ||
                                        ch == '_' || ch == '-';
                             })) {
                error = LineError(line_number,
                                  "expected capture <safe-label> <frame>");
                return false;
            }
            captures_.push_back(std::move(capture));
        } else if (kind == "stop") {
            std::uint64_t frame = 0;
            std::string frame_text;
            std::string extra;
            if (!(fields >> frame_text) || (fields >> extra) ||
                !ParseUint64(frame_text, frame) || stop_frame_.has_value()) {
                error = LineError(line_number,
                                  "expected one stop <frame>");
                return false;
            }
            stop_frame_ = frame;
        } else {
            error = LineError(line_number, "unknown command: " + kind);
            return false;
        }
    }
    std::stable_sort(spans_.begin(), spans_.end(),
                     [](const Span& lhs, const Span& rhs) {
                         return lhs.start < rhs.start;
                     });
    error.clear();
    return true;
}

bool FrameInputScript::LoadFile(const std::string& path, std::string& error) {
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        error = "cannot open input script: " + path;
        return false;
    }
    std::ostringstream text;
    text << input.rdbuf();
    return Parse(text.str(), error);
}

void FrameInputScript::Apply(PadState& pad,
                             std::uint64_t frame) const noexcept {
    for (const auto& span : spans_) {
        if (frame < span.start || frame >= span.start + span.frames) {
            continue;
        }
        if (span.kind == Span::Kind::left_axis) {
            pad.left_x = span.x;
            pad.left_y = span.y;
        } else {
            for (std::uint32_t bit = 1; bit <= (1U << 12U); bit <<= 1U) {
                if ((span.buttons & bit) != 0) {
                    ApplyButton(bit, pad);
                }
            }
        }
    }
}

std::vector<std::string> FrameInputScript::AppliedChanges(
    std::uint64_t frame) const {
    std::vector<std::string> changes;
    for (const auto& span : spans_) {
        if (frame == span.start) {
            changes.push_back("input apply @" + std::to_string(frame) +
                              ": " + span.source);
        }
        if (frame == span.start + span.frames) {
            changes.push_back("input release @" + std::to_string(frame) +
                              ": " + span.source);
        }
    }
    return changes;
}

std::optional<std::string> FrameInputScript::CaptureLabel(
    std::uint64_t frame) const {
    for (const auto& capture : captures_) {
        if (capture.frame == frame) {
            return capture.label;
        }
    }
    return std::nullopt;
}

bool FrameInputScript::ShouldStop(std::uint64_t frame) const noexcept {
    return stop_frame_.has_value() && *stop_frame_ == frame;
}

} // namespace azahar360
