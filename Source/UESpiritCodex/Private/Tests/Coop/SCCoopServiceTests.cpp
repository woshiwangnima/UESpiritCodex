#include "Services/Coop/SCCoopService.h"

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	const TCHAR* Host = TEXT("A");
	const TCHAR* Leader = TEXT("B");
	const TCHAR* Requester = TEXT("C");
	const TCHAR* Outsider = TEXT("D");
	const TCHAR* Monster = TEXT("monster_start_slime");

	void ExpectError(
		FAutomationTestBase& Test, const TCHAR* Description, const FSCCoopResult& Result, ESCCoopErrorCode Expected)
	{
		Test.TestEqual(Description, static_cast<int32>(Result.ErrorCode), static_cast<int32>(Expected));
	}

	void JoinWithActor(FSCCoopService& Service, const FString& PlayerId, const FString& ActorId)
	{
		Service.JoinWorld(PlayerId);
		Service.AuthoritySetActorOwnership(Host, PlayerId, {ActorId});
	}

	void BuildAbcdWorld(FSCCoopService& Service, bool bIncludeOutsider = true)
	{
		Service.AuthoritySetActorOwnership(Host, Host, {TEXT("actor_A")});
		JoinWithActor(Service, Leader, TEXT("actor_B"));
		JoinWithActor(Service, Requester, TEXT("actor_C"));
		if (bIncludeOutsider)
		{
			JoinWithActor(Service, Outsider, TEXT("actor_D"));
		}
		Service.CreateParty(Leader);
		Service.JoinParty(Host);
		Service.JoinParty(Requester);
		Service.AuthoritySetMonsterAvailability(Host, Monster, true);
	}

	FSCCoopResult RequestAndConfirm(FSCCoopService& Service, FString& OutEncounterId)
	{
		const FSCCoopResult Request = Service.RequestEncounter(Requester, Monster);
		if (!Request.IsSuccess())
		{
			return Request;
		}
		const FSCCoopResult Confirm = Service.ConfirmEncounter(Leader, Request.RequestId);
		OutEncounterId = Confirm.EncounterId;
		return Confirm;
	}
} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSCCoopWorldMembershipTest,
	"SC.Integration.Coop.HostWorldJoinLeaveIsIdempotentAndLimitedToFour",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSCCoopWorldMembershipTest::RunTest(const FString& Parameters)
{
	FSCCoopService Service(TEXT("world_membership"), Host);
	TestEqual(TEXT("The host is the first world member"), Service.GetWorldMemberIds().Num(), 1);
	TestTrue(TEXT("The host identity is independent from party leadership"), Service.GetHostPlayerId() == Host);

	TestTrue(TEXT("B joins"), Service.JoinWorld(Leader).IsSuccess());
	TestTrue(TEXT("C joins"), Service.JoinWorld(Requester).IsSuccess());
	TestTrue(TEXT("D joins"), Service.JoinWorld(Outsider).IsSuccess());
	TestEqual(TEXT("A B C D fill the world"), Service.GetWorldMemberIds().Num(), 4);

	const FSCCoopResult DuplicateJoin = Service.JoinWorld(Outsider);
	TestTrue(TEXT("A repeated join is an idempotent success"), DuplicateJoin.IsSuccess());
	TestTrue(TEXT("A repeated join is marked as a duplicate"), DuplicateJoin.bIsDuplicate);
	TestEqual(TEXT("A repeated join does not consume another slot"), Service.GetWorldMemberIds().Num(), 4);
	ExpectError(
		*this,
		TEXT("E cannot exceed the four-player world cap"), Service.JoinWorld(TEXT("E")), ESCCoopErrorCode::WorldFull);
	ExpectError(
		*this,
		TEXT("The host cannot leave without tearing down the world"),
			Service.LeaveWorld(Host),
			ESCCoopErrorCode::HostCannotLeave);

	TestTrue(TEXT("D can leave"), Service.LeaveWorld(Outsider).IsSuccess());
	TestFalse(TEXT("D is no longer a world member"), Service.IsWorldMember(Outsider));
	TestTrue(TEXT("E can use the released slot"), Service.JoinWorld(TEXT("E")).IsSuccess());
	TestEqual(TEXT("The world still has four members"), Service.GetWorldMemberIds().Num(), 4);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSCCoopAbcdAuthorityScenarioTest,
	"SC.Integration.Coop.ABCDLeadershipControlAndHostRewardAuthority",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSCCoopAbcdAuthorityScenarioTest::RunTest(const FString& Parameters)
{
	FSCCoopService Service(TEXT("world_abcd"), Host);
	BuildAbcdWorld(Service);

	TestEqual(TEXT("The world contains A B C D"), Service.GetWorldMemberIds().Num(), 4);
	TestEqual(TEXT("Only A B C joined the party"), Service.GetPartyMemberIds().Num(), 3);
	TestTrue(TEXT("A owns the world"), Service.GetHostPlayerId() == Host);
	TestTrue(TEXT("B independently leads the party"), Service.GetPartyLeaderId() == Leader);
	TestFalse(TEXT("D remains outside the party"), Service.IsPartyMember(Outsider));

	ExpectError(
		*this,
		TEXT("The leader does not use the non-leader confirmation request flow"),
			Service.RequestEncounter(Leader, Monster),
			ESCCoopErrorCode::LeaderCannotRequest);
	ExpectError(
		*this,
		TEXT("D cannot pull the party into an encounter"),
			Service.RequestEncounter(Outsider, Monster),
			ESCCoopErrorCode::NotPartyMember);

	const FSCCoopResult Request = Service.RequestEncounter(Requester, Monster);
	TestTrue(TEXT("C creates a pending encounter request"), Request.IsSuccess());
	TestFalse(TEXT("The request has not started a battle"), Request.bIsDuplicate);
	const FSCCoopResult DuplicateRequest = Service.RequestEncounter(Requester, Monster);
	TestTrue(TEXT("A repeated contact deduplicates to the same pending request"), DuplicateRequest.IsSuccess());
	TestTrue(TEXT("The repeated contact is marked duplicate"), DuplicateRequest.bIsDuplicate);
	TestEqual(TEXT("The repeated contact keeps the request ID"), DuplicateRequest.RequestId, Request.RequestId);

	FSCCoopEncounterRequest Pending;
	TestTrue(TEXT("The leader can read the pending request"), Service.TryGetPendingRequest(Pending));
	TestEqual(TEXT("The request binds C as requester"), Pending.RequesterPlayerId, FString(Requester));
	TestEqual(TEXT("The request binds B as confirming leader"), Pending.LeaderPlayerId, FString(Leader));
	TestEqual(
		TEXT("The request binds the current roster revision"), Pending.RosterRevision, Service.GetPartyRosterRevision());
	TestEqual(TEXT("The request binds the exact three-person roster"), Pending.PartyMemberIds.Num(), 3);

	ExpectError(
		*this,
		TEXT("World ownership does not let A confirm for B"),
			Service.ConfirmEncounter(Host, Request.RequestId),
			ESCCoopErrorCode::NotPartyLeader);
	const FSCCoopResult Confirm = Service.ConfirmEncounter(Leader, Request.RequestId);
	TestTrue(TEXT("B confirms C's request"), Confirm.IsSuccess());
	TestFalse(TEXT("The first confirmation is not a duplicate"), Confirm.bIsDuplicate);
	TestEqual(TEXT("Exactly one encounter was created"), Service.GetCreatedEncounterCount(), 1);
	const FSCCoopResult DuplicateConfirm = Service.ConfirmEncounter(Leader, Request.RequestId);
	TestTrue(TEXT("A retried confirmation returns the existing result"), DuplicateConfirm.IsSuccess());
	TestTrue(TEXT("The retried confirmation is marked duplicate"), DuplicateConfirm.bIsDuplicate);
	TestEqual(
		TEXT("The retried confirmation keeps the encounter ID"), DuplicateConfirm.EncounterId, Confirm.EncounterId);
	TestEqual(
		TEXT("The duplicate confirmation does not create another encounter"), Service.GetCreatedEncounterCount(), 1);

	FSCCoopEncounter Encounter;
	TestTrue(TEXT("The created encounter can be inspected"), Service.TryGetEncounter(Confirm.EncounterId, Encounter));
	TestEqual(TEXT("Only party actors enter the encounter"), Encounter.Actors.Num(), 3);
	TestFalse(
		TEXT("D's actor was not pulled into combat"),
			Encounter.Actors.ContainsByPredicate(
				[](const FSCCoopActorControl& Actor) { return Actor.OwnerPlayerId == Outsider; }));

	ExpectError(
		*this,
		TEXT("B cannot invoke the trusted current-actor adapter"),
			Service.AuthoritySetCurrentActor(Leader, Confirm.EncounterId, TEXT("actor_B")), ESCCoopErrorCode::NotHost);
	ExpectError(
		*this,
		TEXT("B cannot directly write monster availability"),
			Service.AuthoritySetMonsterAvailability(Leader, Monster, true),
			ESCCoopErrorCode::NotHost);
	ExpectError(
		*this,
		TEXT("B cannot reassign C's actor ownership"),
			Service.AuthoritySetActorOwnership(Leader, Requester, {TEXT("actor_B")}), ESCCoopErrorCode::NotHost);
	TestTrue(
		TEXT("The host combat adapter selects B's current actor"),
			Service.AuthoritySetCurrentActor(Host, Confirm.EncounterId, TEXT("actor_B")).IsSuccess());

	ExpectError(
		*this,
		TEXT("C cannot command B's actor"),
			Service.SubmitActorCommand(
				Requester, Confirm.EncounterId, TEXT("actor_B"), TEXT("c-on-b")), ESCCoopErrorCode::ActorNotControlled);
	ExpectError(
		*this,
		TEXT("D cannot command a participant actor"),
			Service.SubmitActorCommand(
				Outsider, Confirm.EncounterId, TEXT("actor_B"), TEXT("d-on-b")), ESCCoopErrorCode::ActorNotControlled);
	ExpectError(
		*this,
		TEXT("Leadership does not let B command C's actor"),
			Service.SubmitActorCommand(
				Leader, Confirm.EncounterId, TEXT("actor_C"), TEXT("b-on-c")), ESCCoopErrorCode::ActorNotControlled);

	const FSCCoopResult BCommand =
		Service.SubmitActorCommand(Leader, Confirm.EncounterId, TEXT("actor_B"), TEXT("b-command-1"));
	TestTrue(TEXT("B commands B's current actor"), BCommand.IsSuccess());
	TestEqual(
		TEXT("The first accepted command receives sequence one"), BCommand.CommandSequence, static_cast<int64>(1));
	const FSCCoopResult DuplicateCommand =
		Service.SubmitActorCommand(Leader, Confirm.EncounterId, TEXT("actor_B"), TEXT("b-command-1"));
	TestTrue(TEXT("A retried actor command is idempotent"), DuplicateCommand.IsSuccess());
	TestTrue(TEXT("The retried actor command is marked duplicate"), DuplicateCommand.bIsDuplicate);
	TestEqual(
		TEXT("The retried actor command keeps its sequence"),
			DuplicateCommand.CommandSequence,
			BCommand.CommandSequence);
	TestEqual(
		TEXT("A duplicate actor command is not executed twice"),
			Service.GetAcceptedCommandCount(Confirm.EncounterId),
			1);

	TestTrue(
		TEXT("The combat adapter advances to C's actor"),
			Service.AuthoritySetCurrentActor(Host, Confirm.EncounterId, TEXT("actor_C")).IsSuccess());
	TestTrue(
		TEXT("C commands C's current actor"),
			Service.SubmitActorCommand(
				Requester, Confirm.EncounterId, TEXT("actor_C"), TEXT("c-command-1")).IsSuccess());
	ExpectError(
		*this,
		TEXT("C cannot issue another command for B after the turn moved"),
			Service.SubmitActorCommand(
				Requester,
				Confirm.EncounterId,
				TEXT("actor_B"), TEXT("c-on-b-2")),
				ESCCoopErrorCode::ActorNotControlled);
	ExpectError(
		*this,
		TEXT("B cannot issue a new command after the turn moved to C"),
			Service.SubmitActorCommand(
				Leader, Confirm.EncounterId, TEXT("actor_B"), TEXT("b-command-2")), ESCCoopErrorCode::NotCurrentActor);
	TestEqual(
		TEXT("Only B and C's own commands were accepted"), Service.GetAcceptedCommandCount(Confirm.EncounterId), 2);

	ExpectError(
		*this,
		TEXT("The party leader cannot settle rewards into their own world"),
			Service.AuthoritySettleEncounter(Leader, Confirm.EncounterId, ESCCoopBattleResult::Victory, {120, 30}),
			ESCCoopErrorCode::NotHost);
	const FSCCoopResult Settlement =
		Service.AuthoritySettleEncounter(Host, Confirm.EncounterId, ESCCoopBattleResult::Victory, {120, 30});
	TestTrue(TEXT("A settles the victory into A's host world"), Settlement.IsSuccess());
	TestEqual(TEXT("Host experience is granted once"), Service.GetHostWorldExperience(), static_cast<int64>(120));
	TestEqual(TEXT("Host gold is granted once"), Service.GetHostWorldGold(), static_cast<int64>(30));

	const FSCCoopResult DuplicateSettlement =
		Service.AuthoritySettleEncounter(Host, Confirm.EncounterId, ESCCoopBattleResult::Victory, {999, 999});
	TestTrue(TEXT("A repeated completion callback returns the recorded settlement"), DuplicateSettlement.IsSuccess());
	TestTrue(TEXT("The repeated settlement is marked duplicate"), DuplicateSettlement.bIsDuplicate);
	TestEqual(
		TEXT("A repeated callback does not change host experience"),
			Service.GetHostWorldExperience(),
			static_cast<int64>(120));
	TestEqual(
		TEXT("A repeated callback does not change host gold"), Service.GetHostWorldGold(), static_cast<int64>(30));
	TestEqual(TEXT("The encounter has exactly one settlement record"), Service.GetSettlementCount(), 1);

	FSCCoopSettlement RecordedSettlement;
	TestTrue(
		TEXT("The original reward is retained"), Service.TryGetSettlement(Confirm.EncounterId, RecordedSettlement));
	TestEqual(
		TEXT("A conflicting retry cannot replace recorded experience"),
			RecordedSettlement.Reward.Experience,
			static_cast<int64>(120));
	TestEqual(
		TEXT("A conflicting retry cannot replace recorded gold"),
			RecordedSettlement.Reward.Gold,
			static_cast<int64>(30));
	ExpectError(
		*this,
		TEXT("No actor command is accepted after settlement"),
			Service.SubmitActorCommand(
				Requester,
				Confirm.EncounterId,
				TEXT("actor_C"), TEXT("too-late")),
				ESCCoopErrorCode::EncounterNotActive);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSCCoopCancelledAndMovedRosterTest,
	"SC.Integration.Coop.CancelRejectMoveLeaveAndLeaderChangeInvalidateRequests",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSCCoopCancelledAndMovedRosterTest::RunTest(const FString& Parameters)
{
	FSCCoopService Service(TEXT("world_request_changes"), Host);
	BuildAbcdWorld(Service, false);

	const FSCCoopResult Cancelled = Service.RequestEncounter(Requester, Monster);
	TestTrue(TEXT("C creates the request to cancel"), Cancelled.IsSuccess());
	TestTrue(
		TEXT("C can cancel their own request"),
			Service.CancelEncounterRequest(Requester, Cancelled.RequestId).IsSuccess());
	ExpectError(
		*this,
		TEXT("B cannot confirm C's cancelled request"),
			Service.ConfirmEncounter(Leader, Cancelled.RequestId),
			ESCCoopErrorCode::RequestNotPending);
	TestEqual(TEXT("Cancellation creates no battle"), Service.GetCreatedEncounterCount(), 0);

	const FSCCoopResult Moved = Service.RequestEncounter(Requester, Monster);
	const uint64 BeforeMoveRevision = Service.GetPartyRosterRevision();
	TestTrue(TEXT("C creates a request before a roster move"), Moved.IsSuccess());
	TestTrue(TEXT("B moves C within the party roster"), Service.MovePartyMember(Leader, Requester, 0).IsSuccess());
	TestTrue(TEXT("Moving the roster increments its revision"), Service.GetPartyRosterRevision() > BeforeMoveRevision);
	FSCCoopEncounterRequest MovedSnapshot;
	TestTrue(TEXT("The old request remains queryable"), Service.TryGetRequest(Moved.RequestId, MovedSnapshot));
	TestTrue(
		TEXT("The roster move invalidates the old request"), MovedSnapshot.State == ESCCoopRequestState::Invalidated);
	ExpectError(
		*this,
		TEXT("The old request cannot be confirmed after a roster move"),
			Service.ConfirmEncounter(Leader, Moved.RequestId),
			ESCCoopErrorCode::RequestInvalidated);
	TestEqual(TEXT("A moved roster still creates no battle"), Service.GetCreatedEncounterCount(), 0);

	const FSCCoopResult Rejected = Service.RequestEncounter(Requester, Monster);
	TestTrue(TEXT("C creates a fresh request on the moved roster"), Rejected.IsSuccess());
	TestTrue(TEXT("B rejects the fresh request"), Service.RejectEncounter(Leader, Rejected.RequestId).IsSuccess());
	ExpectError(
		*this,
		TEXT("A rejected request cannot later be confirmed"),
			Service.ConfirmEncounter(Leader, Rejected.RequestId),
			ESCCoopErrorCode::RequestNotPending);
	TestEqual(TEXT("Rejection creates no battle"), Service.GetCreatedEncounterCount(), 0);

	const FSCCoopResult LeavingRequester = Service.RequestEncounter(Requester, Monster);
	TestTrue(TEXT("C creates a request before leaving"), LeavingRequester.IsSuccess());
	TestTrue(TEXT("C leaves the world and party"), Service.LeaveWorld(Requester).IsSuccess());
	FSCCoopEncounterRequest LeaveSnapshot;
	TestTrue(
		TEXT("The leaving requester's old request is retained"),
			Service.TryGetRequest(LeavingRequester.RequestId, LeaveSnapshot));
	TestTrue(
		TEXT("A requester leaving invalidates the request"), LeaveSnapshot.State == ESCCoopRequestState::Invalidated);
	ExpectError(
		*this,
		TEXT("The departed requester's encounter cannot start"),
			Service.ConfirmEncounter(Leader, LeavingRequester.RequestId),
			ESCCoopErrorCode::RequestInvalidated);

	JoinWithActor(Service, Requester, TEXT("actor_C"));
	TestTrue(TEXT("C can rejoin the changed party"), Service.JoinParty(Requester).IsSuccess());
	const FSCCoopResult LeaderChanged = Service.RequestEncounter(Requester, Monster);
	TestTrue(TEXT("C requests on the new roster"), LeaderChanged.IsSuccess());
	TestTrue(TEXT("B transfers leadership to A"), Service.TransferPartyLeadership(Leader, Host).IsSuccess());
	ExpectError(
		*this,
		TEXT("Former leader B cannot confirm after the transfer"),
			Service.ConfirmEncounter(Leader, LeaderChanged.RequestId),
			ESCCoopErrorCode::NotPartyLeader);
	ExpectError(
		*this,
		TEXT("New leader A cannot revive the invalidated request"),
			Service.ConfirmEncounter(Host, LeaderChanged.RequestId),
			ESCCoopErrorCode::RequestInvalidated);
	TestEqual(
		TEXT("No cancellation or roster transition ever created a battle"), Service.GetCreatedEncounterCount(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSCCoopRequestLifecycleTest,
	"SC.Integration.Coop.TimeoutMonsterLossAndDisbandInvalidatePendingRequests",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSCCoopRequestLifecycleTest::RunTest(const FString& Parameters)
{
	FSCCoopService Service(TEXT("world_request_lifecycle"), Host, 5.0);
	BuildAbcdWorld(Service, false);

	const FSCCoopResult Expiring = Service.RequestEncounter(Requester, Monster);
	TestTrue(TEXT("C creates a timed request"), Expiring.IsSuccess());
	ExpectError(
		*this,
		TEXT("A guest cannot advance authoritative request time"),
			Service.AuthorityAdvanceTime(Requester, 6.0),
			ESCCoopErrorCode::NotHost);
	TestTrue(TEXT("The host advances beyond the request timeout"), Service.AuthorityAdvanceTime(Host, 6.0).IsSuccess());
	FSCCoopEncounterRequest ExpiredSnapshot;
	TestTrue(TEXT("The expired request is retained"), Service.TryGetRequest(Expiring.RequestId, ExpiredSnapshot));
	TestTrue(TEXT("The request has the expired state"), ExpiredSnapshot.State == ESCCoopRequestState::Expired);
	ExpectError(
		*this,
		TEXT("An expired request cannot be confirmed"),
			Service.ConfirmEncounter(Leader, Expiring.RequestId),
			ESCCoopErrorCode::RequestInvalidated);

	const FSCCoopResult MonsterLost = Service.RequestEncounter(Requester, Monster);
	TestTrue(TEXT("C creates a request for an available monster"), MonsterLost.IsSuccess());
	TestTrue(
		TEXT("The host marks the monster unavailable"),
			Service.AuthoritySetMonsterAvailability(Host, Monster, false).IsSuccess());
	ExpectError(
		*this,
		TEXT("A lost monster invalidates confirmation"),
			Service.ConfirmEncounter(Leader, MonsterLost.RequestId),
			ESCCoopErrorCode::RequestInvalidated);
	ExpectError(
		*this,
		TEXT("An unavailable monster rejects a new request"),
			Service.RequestEncounter(Requester, Monster),
			ESCCoopErrorCode::MonsterUnavailable);

	TestTrue(
		TEXT("The host can restore monster availability outside battle"),
			Service.AuthoritySetMonsterAvailability(Host, Monster, true).IsSuccess());
	const FSCCoopResult Disbanded = Service.RequestEncounter(Requester, Monster);
	TestTrue(TEXT("C creates a request before disbanding"), Disbanded.IsSuccess());
	TestTrue(TEXT("B disbands the party"), Service.DisbandParty(Leader).IsSuccess());
	TestFalse(TEXT("The party no longer exists"), Service.IsPartyMember(Requester));
	FSCCoopEncounterRequest DisbandedSnapshot;
	TestTrue(
		TEXT("The disbanded party request is retained"), Service.TryGetRequest(Disbanded.RequestId, DisbandedSnapshot));
	TestTrue(TEXT("Disbanding invalidates the request"), DisbandedSnapshot.State == ESCCoopRequestState::Invalidated);
	TestEqual(TEXT("No invalidated lifecycle path created a battle"), Service.GetCreatedEncounterCount(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSCCoopRetreatSettlementTest,
	"SC.Integration.Coop.NonVictoryRewardsAreRejectedAndSettlementIsAtomic",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSCCoopRetreatSettlementTest::RunTest(const FString& Parameters)
{
	FSCCoopService Service(TEXT("world_retreat"), Host);
	BuildAbcdWorld(Service, false);
	FString EncounterId;
	TestTrue(TEXT("B confirms C's encounter"), RequestAndConfirm(Service, EncounterId).IsSuccess());

	ExpectError(
		*this,
		TEXT("A retreat cannot smuggle positive rewards into the host ledger"),
			Service.AuthoritySettleEncounter(Host, EncounterId, ESCCoopBattleResult::Retreat, {50, 10}),
			ESCCoopErrorCode::InvalidReward);
	TestEqual(
		TEXT("Rejected rewards do not change experience"), Service.GetHostWorldExperience(), static_cast<int64>(0));
	TestEqual(TEXT("Rejected rewards do not change gold"), Service.GetHostWorldGold(), static_cast<int64>(0));
	TestEqual(TEXT("Rejected rewards do not create a settlement"), Service.GetSettlementCount(), 0);
	TestEqual(TEXT("The encounter remains active after invalid input"), Service.GetActiveEncounterId(), EncounterId);

	TestTrue(
		TEXT("A zero-reward retreat settles normally"),
			Service.AuthoritySettleEncounter(Host, EncounterId, ESCCoopBattleResult::Retreat, {}).IsSuccess());
	TestEqual(TEXT("Retreat grants no experience"), Service.GetHostWorldExperience(), static_cast<int64>(0));
	TestEqual(TEXT("Retreat grants no gold"), Service.GetHostWorldGold(), static_cast<int64>(0));
	const FSCCoopResult RetryAsVictory =
		Service.AuthoritySettleEncounter(Host, EncounterId, ESCCoopBattleResult::Victory, {1000, 1000});
	TestTrue(TEXT("A later retry returns the existing retreat settlement"), RetryAsVictory.IsSuccess());
	TestTrue(TEXT("The later retry is a duplicate"), RetryAsVictory.bIsDuplicate);
	TestEqual(
		TEXT("The retry cannot turn retreat into a rewarded victory"),
			Service.GetHostWorldExperience(),
			static_cast<int64>(0));

	TestTrue(
		TEXT("A retreated-from monster can be encountered again"),
			Service.RequestEncounter(Requester, Monster).IsSuccess());
	FSCCoopEncounterRequest Pending;
	TestTrue(TEXT("The new request is pending"), Service.TryGetPendingRequest(Pending));
	TestTrue(TEXT("B can confirm the new encounter"), Service.ConfirmEncounter(Leader, Pending.RequestId).IsSuccess());
	TestEqual(TEXT("The fresh request creates a distinct second encounter"), Service.GetCreatedEncounterCount(), 2);
	return true;
}

#endif
