#pragma once

#include <memory>
#include <string_view>

class System;

class IGame
{
public:
    virtual ~IGame() = default;
    IGame() = default;
    IGame(const IGame&) = delete;
    IGame& operator=(const IGame&) = delete;
    IGame(IGame&&) = delete;
    IGame& operator=(IGame&&) = delete;

    virtual void Tick(System& system) = 0;
    virtual bool IsRunning() const = 0;
};

std::string_view GetGameName();
std::unique_ptr<IGame> CreateGame();
