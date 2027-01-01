#ifndef SC_PDFLITE_FORM_H
#define SC_PDFLITE_FORM_H

#include <sc/pdflite/image.h>
#include <sc/pdflite/object.h>

#include <sc/geometry/size.h>

#include <memory>
#include <string>
#include <string_view>

namespace sc::pdflite {
    class document;

    // Content drawn once and placed many times: a form XObject (ISO 32000-1, 8.10) that a
    // document records between begin_form() and end_form(), with the fonts, pictures and graphics
    // states it uses. Drawn like any picture (document::image(), content::draw()): its box, from
    // the top-left corner as it was drawn, is the unit square placed. Copies are the same form, so
    // the file holds it once however many pages, or other forms, show it.
    class form : public image {
    public:
        // Its box's size, in the units it was drawn in.
        [[nodiscard]] sc::size size() const override;

        [[nodiscard]] std::string_view prefix() const override { return "Fm"; }

        void write(file &out, std::uint32_t id) const override;

        [[nodiscard]] std::shared_ptr<const image> clone() const override { return std::make_shared<form>(*this); }

        [[nodiscard]] const void *identity() const override { return recorded_.get(); }

    private:
        friend class document;

        struct recorded {
            double width, height;
            std::string content;
            dictionary resources;
        };

        explicit form(std::shared_ptr<const recorded> what) : recorded_(std::move(what)) {}

        std::shared_ptr<const recorded> recorded_;
    };
}

#endif //SC_PDFLITE_FORM_H
