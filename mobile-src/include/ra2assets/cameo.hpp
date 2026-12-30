#pragma once
#include "ra2assets/mix.hpp"
#include "ra2assets/shp.hpp"
#include <exception>
namespace ra2assets {
class CameoLibrary {
    std::vector<MixFile> packs;
    void add(const MixFile& parent, const char* name) {
        try { packs.push_back(parent.open_nested(name)); }
        catch (const std::exception&) {}
    }
public:
    explicit CameoLibrary(const std::string& dir, const MixFile* base=nullptr) {
        try {
            auto md=MixFile::open_path(dir+"langmd.mix");
            add(md,"cameomd.mix");
            add(md,"cameo.mix");
        } catch (const std::exception&) {}
        if (base) add(*base,"cameo.mix");
        else try { add(MixFile::open_path(dir+"language.mix"),"cameo.mix"); }
             catch (const std::exception&) {}
    }
    bool load(const std::string& name, ShpFile& out) const {
        for (const auto& p:packs) try {
            if (auto e=p.find(name)) {
                auto image=ShpFile::load(p.read(*e));
                if (image.count()>0) { out=std::move(image); return true; }
            }
        } catch (const std::exception&) {}
        return false;
    }
};
}
