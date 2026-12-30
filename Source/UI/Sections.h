#pragma once
#include "DesignSystem/Hardware.h"
namespace sounce::ui {
std::unique_ptr<Panel> mixerPanel(Host&);
std::unique_ptr<Panel> rackPanel(Host&);
std::unique_ptr<Panel> flowPanel(Host&);
}
