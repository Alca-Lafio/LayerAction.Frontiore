#include "../../headerFolder/System/UIAreaGuard.h"

void UIAreaGuard::AddArea(enum_UIAreaID id, objPos area) {
	UIAreaData supdata = {};

	supdata.AreaID = id;
	supdata.AreaPos = area;

	vecAreaList.push_back(supdata);
}

bool UIAreaGuard::IsInsideUIArea(Vector2 screenPos) const {

	for (auto& s : vecAreaList) {
		//範囲内ならture
		if (s.AreaPos.start.x <= screenPos.x && screenPos.x < s.AreaPos.end.x &&
			s.AreaPos.start.y <= screenPos.y && screenPos.y < s.AreaPos.end.y) {
			return true;
		}
	}

	return false;
}
