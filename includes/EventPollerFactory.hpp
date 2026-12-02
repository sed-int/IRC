#ifndef EVENTPOLLERFACTORY_HPP
#define EVENTPOLLERFACTORY_HPP
#include <memory>
#include "IEventPoller.hpp"

std::unique_ptr<IEventPoller> CreateEventPoller();
#endif
