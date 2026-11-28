#include "hitbox.h"

#include "framework/tools/sfmlcompat.h"

Hitbox::Hitbox(const sf::FloatRect& rect, const sf::Vector2f& offset) : _rect_px(rect), _offset_px(offset)
{
}

sf::FloatRect Hitbox::getRectTranslated() const
{
   sf::FloatRect rect = _rect_px;
   rect.position.x += _offset_px.x;
   rect.position.y += _offset_px.y;
   return rect;
}

bool Hitbox::intersects(const sf::FloatRect& rect_px) const
{
   return _enabled && sfcompat::findIntersection(getRectTranslated(), rect_px).has_value();
}
