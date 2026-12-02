#ifndef REPOSITORYFACTORY_HPP
#define REPOSITORYFACTORY_HPP

#include <memory>
#include "UserRepository.hpp"
#include "ChannelRepository.hpp"

// Factories transfer ownership; concrete storage types are private to their .cpp files.
std::unique_ptr<UserRepository> CreateUserRepository();
std::unique_ptr<ChannelRepository> CreateChannelRepository();
#endif
