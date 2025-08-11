#pragma once
#include "common/ActionRequest.h"
#include <string>

namespace UserCommon_206825176_319089256 {
    inline std::string to_string(::ActionRequest action) {
        switch (action) {
            case ::ActionRequest::MoveForward:     return "MoveForward";
            case ::ActionRequest::MoveBackward:    return "MoveBackward";
            case ::ActionRequest::RotateLeft90:    return "RotateLeft90";
            case ::ActionRequest::RotateRight90:   return "RotateRight90";
            case ::ActionRequest::RotateLeft45:    return "RotateLeft45";
            case ::ActionRequest::RotateRight45:   return "RotateRight45";
            case ::ActionRequest::Shoot:           return "Shoot";
            case ::ActionRequest::GetBattleInfo:   return "GetBattleInfo";
            case ::ActionRequest::DoNothing:       return "DoNothing";
        }
        return "Unknown";
    }
}
