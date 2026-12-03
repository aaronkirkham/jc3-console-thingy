#pragma once

#include "command.h"
#include "game/clock.h"
#include "game/game_object.h"
#include "game/player_manager.h"
#include "game/spawn_system.h"

#include <mutex>
#include <set>

class SpawnCommand : public ICommand
{
  private:
#pragma pack(push, 1)
    struct PropertyFileEntry {
        uint32_t hash;
        uint32_t data;
        uint8_t  type;
    };

    struct PropertyFileResult {
        uint8_t *          base;
        PropertyFileEntry *entry;
        uint8_t            error;
    };
#pragma pack(pop)

    inline static std::mutex m_hintMutex;
    inline static std::set<std::string, std::less<>> m_Hints;

  public:
    virtual const char *GetCommand() override
    {
        return "spawn";
    }

    virtual void Initialize() override
    {
        static hk::inject_call<PropertyFileResult *, void *, PropertyFileResult *, uint32_t> add_event_hook(
            0x140EBFBD7);
        add_event_hook.inject([](void *file, PropertyFileResult *buf, uint32_t hash) {
            PropertyFileResult model{};

            add_event_hook.call(file, &model, 0xF71C2A21);

            if (model.base && model.entry) {
                std::lock_guard<std::mutex> lock(m_hintMutex);
                m_Hints.insert((char *)(model.base + model.entry->data));
            }

            return add_event_hook.call(file, buf, hash);
        });
    }

    virtual bool Handler(const std::string &arguments) override
    {
        return SpawnAtAim(arguments);
    }

    static bool SpawnAtAim(const std::string &model)
    {
        if (model.empty() || !jc::IsGameplayActive()) {
            return false;
        }

        const auto manager = jc::CNetworkPlayerManager::Get();
        const auto local   = manager ? manager->m_localPlayer : nullptr;
        const auto player  = local ? local->m_player.get() : nullptr;
        const auto spawner = jc::CSpawnSystem::Get();
        if (!player || !player->m_character || !player->m_aimControl || !spawner) {
            return false;
        }

        auto        transform = player->m_character->m_transform;
        const auto &aimpos    = player->m_aimControl->m_aimPos;

        transform.m[3].x = aimpos.x;
        transform.m[3].y = aimpos.y + 1.0f;
        transform.m[3].z = aimpos.z;

        spawner->Spawn(model, transform, [](const jc::spawned_objects &, void *) {});

        return true;
    }

    static bool IsRegistered(const char *model)
    {
        std::lock_guard<std::mutex> lock(m_hintMutex);
        return m_Hints.find(model) != m_Hints.end();
    }

    virtual std::vector<std::string> GetHints(const std::string &arguments) override
    {
        std::lock_guard<std::mutex> lock(m_hintMutex);
        std::vector<std::string> result;
        std::copy_if(m_Hints.begin(), m_Hints.end(), std::back_inserter(result),
                     [&](const std::string &item) { return item.find(arguments) != std::string::npos; });

        return result;
    }
};
