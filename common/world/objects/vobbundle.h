#pragma once

#include <memory>

#include "vob.h"

class VobBundle {
  public:
    VobBundle() = default;
    VobBundle(World& owner, std::string_view filename, Vob::Flags flags);

    void setObjMatrix(const Tempest::Matrix4x4& obj);
    void setShadowless(bool s) { for(auto& i:rootVobs) i->setShadowless(s); }

  private:
    std::vector<std::unique_ptr<Vob>> rootVobs;
  };

