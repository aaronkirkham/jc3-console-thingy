#pragma once

#include <string>
#include <vector>

class ICommand
{
  public:
    virtual ~ICommand() = default;
    virtual const char*              GetCommand() = 0;
    virtual void                     Initialize(){};
    virtual bool                     Handler(const std::string& arguments)  = 0;
    virtual std::vector<std::string> GetHints(const std::string& arguments) = 0;
};
