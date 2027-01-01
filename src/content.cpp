#include <sc/pdflite/content.h>

#include <sc/pdflite/object.h>

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string>

namespace sc::pdflite {
    namespace {
        // Channels outside 0 to 1 are brought to the nearest end, as CSS does with its colours (a
        // colour worked out in floating point can land a hair outside: #990000's green came back as
        // -1.1e-16 from sc-core 2.1.1); one that isn't a number at all is refused, the three named.
        std::string colour(const double red, const double green, const double blue) {
            if (!std::isfinite(red) || !std::isfinite(green) || !std::isfinite(blue))
                throw std::invalid_argument("sc::pdflite: a colour channel that isn't a number (red " + std::to_string(red) + ", green " +
                                            std::to_string(green) + ", blue " + std::to_string(blue) + ")");
            return number(std::clamp(red, 0.0, 1.0)) + " " + number(std::clamp(green, 0.0, 1.0)) + " " + number(std::clamp(blue, 0.0, 1.0));
        }
    }

    content::content(const sc::distance page_height) : height_(page_height) {
        number(page_height); // throws when it isn't finite
    }

    void content::op(const std::string_view line) {
        text_.append(line);
        text_ += '\n';
    }

    void content::outside_text(const std::string_view what) const {
        if (in_text_) throw std::logic_error("sc::pdflite: " + std::string{what} + " inside a text object (BT ... ET)");
        if (in_path_) throw std::logic_error("sc::pdflite: " + std::string{what} + " before the path is painted or ended");
    }

    void content::save() {
        outside_text("q");
        op("q");
        saved_.push_back(font_set_);
    }

    void content::restore() {
        outside_text("Q");
        if (saved_.empty()) throw std::logic_error("sc::pdflite: Q without its q");
        op("Q");
        font_set_ = saved_.back(); // the text state is part of the graphics state Q restores
        saved_.pop_back();
    }

    void content::transform(const double a, const double b, const double c, const double d, const sc::distance e, const sc::distance f) {
        outside_text("cm");
        // The flip y -> h - y on both sides of the mapping: [a -b -c d (c h + e) (h - d h - f)].
        op(number(a) + " " + number(-b) + " " + number(-c) + " " + number(d) + " " + number(c * height_ + e) + " " +
           number(height_ - d * height_ - f) + " cm");
    }

    void content::line_width(const sc::distance width) {
        if (in_path_) throw std::logic_error("sc::pdflite: w before the path is painted or ended");
        if (!(width.points() >= 0)) throw std::invalid_argument("sc::pdflite: a negative line width");
        op(number(width) + " w");
    }

    void content::fill_colour(const double red, const double green, const double blue) {
        if (in_path_) throw std::logic_error("sc::pdflite: rg before the path is painted or ended");
        op(colour(red, green, blue) + " rg");
    }

    void content::stroke_colour(const double red, const double green, const double blue) {
        if (in_path_) throw std::logic_error("sc::pdflite: RG before the path is painted or ended");
        op(colour(red, green, blue) + " RG");
    }

    void content::state(const std::string_view resource) {
        if (in_path_) throw std::logic_error("sc::pdflite: gs before the path is painted or ended");
        op(name{resource}.write() + " gs");
    }

    void content::path_step(const std::string_view what) {
        if (in_text_) throw std::logic_error("sc::pdflite: " + std::string{what} + " inside a text object (BT ... ET)");
        if (clipping_) throw std::logic_error("sc::pdflite: " + std::string{what} + " between W and the painting operator");
    }

    void content::move(const sc::distance x, const sc::distance y) {
        path_step("m");
        op(number(x) + " " + number(this->y(y)) + " m");
        in_path_ = true;
    }

    void content::line(const sc::distance x, const sc::distance y) {
        path_step("l");
        if (!in_path_) throw std::logic_error("sc::pdflite: l without a current point (m first)");
        op(number(x) + " " + number(this->y(y)) + " l");
    }

    void content::curve(const sc::distance x1, const sc::distance y1, const sc::distance x2, const sc::distance y2, const sc::distance x3, const sc::distance y3) {
        path_step("c");
        if (!in_path_) throw std::logic_error("sc::pdflite: c without a current point (m first)");
        op(number(x1) + " " + number(y(y1)) + " " + number(x2) + " " + number(y(y2)) + " " + number(x3) + " " + number(y(y3)) + " c");
    }

    void content::close_path() {
        path_step("h");
        if (!in_path_) throw std::logic_error("sc::pdflite: h without a path");
        op("h");
    }

    void content::rectangle(const sc::distance left, const sc::distance top, const sc::distance width, const sc::distance height) {
        path_step("re");
        op(number(left) + " " + number(y(top + height)) + " " + number(width) + " " + number(height) + " re"); // from its bottom-left corner
        in_path_ = true;
    }

    void content::path(const sc::path &shape) {
        for (const auto &step: shape.steps()) {
            switch (step.type) {
                case sc::path::kind::move: move(step.to.x(), step.to.y()); break;
                case sc::path::kind::line: line(step.to.x(), step.to.y()); break;
                case sc::path::kind::cubic: curve(step.first.x(), step.first.y(), step.second.x(), step.second.y(), step.to.x(), step.to.y()); break;
                case sc::path::kind::close: close_path(); break;
            }
        }
    }

    void content::finish_path(const std::string_view line) {
        if (!in_path_) throw std::logic_error("sc::pdflite: " + std::string{line} + " without a path to paint");
        op(line);
        in_path_ = false;
        clipping_ = false;
    }

    void content::fill(const bool even_odd) { finish_path(even_odd ? "f*" : "f"); }

    void content::stroke() { finish_path("S"); }

    void content::fill_and_stroke(const bool even_odd) { finish_path(even_odd ? "B*" : "B"); }

    void content::end_path() { finish_path("n"); }

    void content::paint(const bool filled, const bool stroked, const bool even_odd) {
        if (filled && stroked) fill_and_stroke(even_odd);
        else if (filled) fill(even_odd);
        else if (stroked) stroke();
        else end_path();
    }

    void content::clip(const bool even_odd) {
        if (!in_path_) throw std::logic_error("sc::pdflite: W without a path");
        if (clipping_) throw std::logic_error("sc::pdflite: W twice on one path");
        op(even_odd ? "W*" : "W");
        clipping_ = true;
    }

    void content::begin_text() {
        outside_text("BT");
        op("BT");
        in_text_ = true;
    }

    void content::end_text() {
        if (!in_text_) throw std::logic_error("sc::pdflite: ET without BT");
        op("ET");
        in_text_ = false;
    }

    void content::font(const std::string_view resource, const sc::distance size) {
        if (in_path_) throw std::logic_error("sc::pdflite: Tf before the path is painted or ended");
        op(name{resource}.write() + " " + number(size) + " Tf");
        font_set_ = true;
    }

    void content::text_position(const sc::distance x, const sc::distance y) {
        if (!in_text_) throw std::logic_error("sc::pdflite: Tm outside a text object (BT first)");
        op("1 0 0 1 " + number(x) + " " + number(this->y(y)) + " Tm");
    }

    void content::draw(const std::string_view resource, const sc::transform &placement) {
        outside_text("Do");
        // The unit square is y up in PDF; the flip on both sides of the placement, and the square's
        // own (v = 1 - t), give [a -b -c d (c + e) (h - d - f)].
        const auto &m = placement;
        op("q");
        op(number(m.a()) + " " + number(-m.b()) + " " + number(-m.c()) + " " + number(m.d()) + " " + number(m.c() + m.e()) + " " +
           number(height_ - m.d() - m.f()) + " cm");
        op(name{resource}.write() + " Do");
        op("Q");
    }

    void content::draw(const std::string_view resource, const sc::rect &where) {
        draw(resource, sc::transform{where.width(), 0, 0, where.height(), where.left(), where.top()});
    }

    void content::shade(const std::string_view resource, const sc::transform &placement) {
        outside_text("sh");
        // The shading's coordinates are y down, as the placement's are: only the page's flip after
        // it, y -> h - y, giving [a -b c -d e (h - f)].
        const auto &m = placement;
        op("q");
        op(number(m.a()) + " " + number(-m.b()) + " " + number(m.c()) + " " + number(-m.d()) + " " + number(m.e()) + " " + number(height_ - m.f()) + " cm");
        op(name{resource}.write() + " sh");
        op("Q");
    }

    void content::show(const std::string_view bytes) {
        if (!in_text_) throw std::logic_error("sc::pdflite: Tj outside a text object (BT first)");
        if (!font_set_) throw std::logic_error("sc::pdflite: Tj before a font is set (Tf)");
        op(string{std::string{bytes}}.write() + " Tj");
    }
}
