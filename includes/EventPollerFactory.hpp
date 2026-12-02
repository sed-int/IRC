#ifndef EVENTPOLLERFACTORY_HPP
#define EVENTPOLLERFACTORY_HPP
#include <memory>
#include "IEventPoller.hpp"

std::auto_ptr<IEventPoller> CreateEventPoller();
#endif
