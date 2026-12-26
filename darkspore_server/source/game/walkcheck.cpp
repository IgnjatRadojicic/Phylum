// Include
#include "walkcheck.h"

#include "instance.h"
#include "locomotion.h"
#include "object.h"
#include "objectmanager.h"

#include "utils/functions.h"

#include <algorithm>
#include <fstream>
#include <vector>

namespace {
	constexpr float tickSeconds = 0.05f;
	constexpr uint8_t mobTeam = 2;

	class Checks {
		public:
			Checks(Game::Instance& game, std::ostream& report) : mGame(game), mReport(report) {}

			void CrowdKeepsApart() {
				const glm::vec3 goal(5040, 0, 0);
				std::vector<Game::ObjectPtr> mobs;
				for (int row = 0; row < 3; ++row) {
					for (int column = 0; column < 3; ++column) {
						mobs.push_back(Spawn({ 5000 + column * 4.f, row * 4.f - 4.f, 0 }));
					}
				}
				// One that stands, right on their way.
				const auto standing = Spawn({ 5020, 0, 0 });
				for (const auto& mob : mobs) {
					Walk(mob, goal);
				}
				mobs.push_back(standing);

				float nearest = 1000;
				for (int ticks = 0; ticks < 800; ++ticks) {
					mGame.GetObjectManager().Update(tickSeconds);
					nearest = std::min(nearest, NearestPair(mobs));
				}
				const float bodies = standing->GetFootprintRadius() * 2;
				const auto arrived = std::ranges::count_if(mobs, [&](const auto& mob) { return glm::distance(mob->GetPosition(), goal) < 12; });
				const bool stillWalking = std::ranges::any_of(mobs, [](const auto& mob) { return mob->GetLocomotionData()->GetWalkDistanceLeft() > 0; });
				Report("crowd-keeps-apart", nearest > bodies - 0.1f && arrived == 9 && !stillWalking);
				mReport << " nearest=" << nearest << " bodies=" << bodies << " arrived=" << arrived << " stillWalking=" << stillWalking << "\n";
				Remove(mobs);
			}

			void WhoStandsAsideIsPassed() {
				const auto walker = Spawn({ 5000, 100, 0 });
				const auto beside = Spawn({ 5010, 100 + walker->GetFootprintRadius() * 2 + 0.2f, 0 });
				Walk(walker, { 5020, 100, 0 });
				const float speed = walker->GetWalkingSpeed();
				const int ticksNeeded = static_cast<int>(20 / speed / tickSeconds) + 2;
				for (int ticks = 0; ticks < ticksNeeded; ++ticks) {
					mGame.GetObjectManager().Update(tickSeconds);
				}
				Report("who-stands-aside-is-passed", glm::distance(walker->GetPosition(), glm::vec3(5020, 100, 0)) < 0.1f);
				mReport << " at=" << walker->GetPosition().x << " speed=" << speed << "\n";
				Remove({ walker, beside });
			}

			// An elite grows after it was made, and must not end up on the walking map of the giants.
			void GrownWalksAsBefore() {
				const auto mob = Spawn({ 5000, 200, 0 });
				const float walking = mob->GetWalkingRadius();
				const float footprint = mob->GetFootprintRadius();
				mob->SetAttributeValue(Game::AttributeType::BodyScale, 0.5f);
				Report("grown-walks-as-before", mob->GetWalkingRadius() == walking && mob->GetFootprintRadius() > footprint);
				mReport << " walking=" << mob->GetWalkingRadius() << " footprint=" << mob->GetFootprintRadius() << "\n";
				Remove({ mob });
			}

			// An enemy that circles or backs away gets its goal and then someone to look at (ability_circle_target).
			// The second order ended the walk.
			void WalksOnWhileLookingAtSomeone() {
				const glm::vec3 goal(5010, 300, 0);
				const auto mob = Spawn({ 5000, 300, 0 });
				const auto enemy = Spawn({ 5005, 310, 0 });
				auto& locomotion = *mob->GetLocomotionData();
				locomotion.SetGoalPosition(goal);
				mGame.MoveObject(mob, locomotion);
				locomotion.FaceObjectDuringMove(enemy);
				mGame.MoveObject(mob, locomotion);
				for (int ticks = 0; ticks < 200; ++ticks) {
					mGame.GetObjectManager().Update(tickSeconds);
				}
				Report("walks-on-while-looking-at-someone", glm::distance(mob->GetPosition(), goal) < 0.1f && locomotion.GetTargetId() == enemy->GetId());
				mReport << " at=" << mob->GetPosition().x << " looks_at_enemy=" << (locomotion.GetTargetId() == enemy->GetId()) << "\n";
				Remove({ mob, enemy });
			}

		private:
			Game::ObjectPtr Spawn(const glm::vec3& position) {
				const auto mob = mGame.GetObjectManager().Create(utils::hash_id("ZelemBasicHybrid.Noun"));
				mob->SetPosition(position);
				mob->SetTeam(mobTeam);
				return mob;
			}

			void Walk(const Game::ObjectPtr& mob, const glm::vec3& goal) {
				mob->GetLocomotionData()->StartWalk({ goal });
			}

			static float NearestPair(const std::vector<Game::ObjectPtr>& mobs) {
				float nearest = 1000;
				for (size_t i = 0; i < mobs.size(); ++i) {
					for (size_t j = 0; j < i; ++j) {
						nearest = std::min(nearest, glm::distance(mobs[i]->GetPosition(), mobs[j]->GetPosition()));
					}
				}
				return nearest;
			}

			void Report(const char* name, bool good) {
				mReport << "WALK " << name << (good ? " good" : " wrong");
			}

			void Remove(const std::vector<Game::ObjectPtr>& mobs) {
				for (const auto& mob : mobs) {
					mob->MarkForDeletion();
				}
				mGame.GetObjectManager().Update(tickSeconds);
			}

		private:
			Game::Instance& mGame;
			std::ostream& mReport;
	};
}

// Game
namespace Game {
	// WalkCheck
	void WalkCheck::Run(Instance& game, const std::filesystem::path& reportPath) {
		std::ofstream report(reportPath);
		Checks checks(game, report);
		checks.CrowdKeepsApart();
		checks.WhoStandsAsideIsPassed();
		checks.GrownWalksAsBefore();
		checks.WalksOnWhileLookingAtSomeone();
	}
}
