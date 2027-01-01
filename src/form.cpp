#include <sc/pdflite/form.h>

#include <sc/pdflite/file.h>

namespace sc::pdflite {
    sc::size form::size() const { return {recorded_->width, recorded_->height}; }

    void form::write(file &out, const std::uint32_t id) const {
        const double w = recorded_->width, h = recorded_->height;
        // Drawn y up in its box, [0 0 w h]; the matrix makes that the unit square content::draw()
        // places, as an SVG's form (svg.h) is.
        out.write_stream(id, dictionary{{"Type", name{"XObject"}}, {"Subtype", name{"Form"}}, {"BBox", array{0, 0, w, h}},
                                        {"Matrix", array{1 / w, 0, 0, 1 / h, 0, 0}}, {"Resources", recorded_->resources}},
                         recorded_->content);
    }
}
