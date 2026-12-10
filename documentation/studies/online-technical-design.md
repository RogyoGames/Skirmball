# Day-one online architecture

**Working proposal, 10 December 2026.** The design should let Rogyo open Réunion and public matchmaking independently on a small budget, then add arenas where people are actually playing. The opening date, provider, funded regions and standby capacity are still open. The [day-one strategy](launch-and-online-play.md) covers the player offer and the opening decision.

## One worldwide service, regional matches

| Role | Proposed deployment and responsibility |
| --- | --- |
| Global entry service | One dedicated host running the C++ HTTPS service and a private PostgreSQL primary. It verifies platform identity and online privileges, issues admission tickets, and owns profiles, account links, friends, blocks and invitations. |
| Regional lobby | One active host per open region initially. Its HTTP service admits authorized seats, handles Réunion and public searches, reserves an arena and returns its address. Regional PostgreSQL is optional. The first design to test keeps confirmed group-to-arena assignments in the global database so a replacement host can recover them. |
| Regional fleet controller | A process on the regional host uses internal OpenStack credentials. It counts ready arenas and machines already starting, orders capacity, and releases a worker after its last match. One controller acts for a region at a time. |
| Arena workers | Regional Linux VMs run the authoritative Unreal C++ referee. Each household connects directly to its assigned arena. Simulation, gameplay packets and scoring stay on this path throughout the match. |

### Sign-in, friends and invitations

1. At first online use, the central service verifies each participating platform profile, resolves its Skirmball identity and checks its privileges. Players can associate an existing profile when changing platforms. The client receives a short-lived signed ticket that its regional lobby can check locally.
2. Friendships are worldwide. In the lobby, the seat that opens **Invite** sees its own friends and can send an invitation or share a temporary Réunion code. The proposed code identifies the owning lobby's region. A guest in Montréal can join a friend's Paris lobby without selecting a region.
3. The social service uses short HTTPS requests. Opening the friends panel fetches the list. Stagger invitation checks while the lobby is visible. At polling time the service can return an outstanding invitation even if the player has changed region. Decide how long invitations remain valid and how quickly they should appear. An external platform check can run asynchronously without holding a database connection while waiting.
4. The group submits one search with its eligible seats, format, client version and measured latency to candidate regions. Keep the couch together. A household split between teams plays locally in the launch design. The entrance region need not host the match. The choice between a worldwide queue and coordinated regional queues remains open. Both designs must prevent duplicate searches and reservations.
5. The selected region reserves a ready arena and issues access for its roster. Public matchmaking may fill vacant seats with bots. One device carries inputs for one to four local seats over one gameplay connection. During a match, the referee decides outcomes. On an ordinary finish, the group returns to its configured lobby.

## Opening, capacity and queues

The first store builds should carry both online flows. Publish the hidden, announced or open state independently for each mode, platform, compatible client version and region. Fetch that small configuration over HTTPS while the menu is visible. At admission, check the current opening state, compatibility, blocks and per-seat privileges. Closing admissions allows assigned matches to finish. Offline play remains available during an outage.

Start a worker before the measured reserve of ready arenas runs out. Count a VM as ready only when its referee can accept a group. If an OpenStack request times out, reconcile it against the provider inventory before ordering a replacement. When demand falls, stop allocating new groups to that worker, wait for the last match, then delete the VM and release billable resources. One VM may host several arenas at the measured density.

Bound concurrent work at each service. Queue sign-ins during an authentication surge and queue whole groups when ready slots, regional quota or budget run out. Give cancellation, status and reconnection to an assigned match priority over new searches. Retrying the same request must recover the same reservation. A full queue should tell the player when service is unavailable. Queue length, acceptable wait and bot-fill delay need a playtest.

## Launch footprint and budget

Central Europe, North America, Asia and South America are the four candidate territories. Rehearse one region first. Before advertising any region, confirm orderable hosts **and** game VMs, local pricing, quota and player latency. OVHcloud is the working OpenStack example. South American availability and cost need separate confirmation. [OVHcloud locations](https://www.ovhcloud.com/en/public-cloud/regions-availability/) · [São Paulo roadmap](https://github.com/ovh/public-cloud-roadmap/issues/904)

| Four-region planning scenario | Monthly estimate before tax |
| --- | ---: |
| Global primary | €100 |
| Four regional primaries at €30–40 each | €120–160 |
| Fixed subtotal with one active host per role | **€220–260** |

Add priced standbys, backups, installation charges and applicable network, address and storage fees to this estimate. Variable compute cost is the sum of each region's allocated VM-hours times its rate, including idle reserve. At an illustrative €0.0913 per VM-hour, 100 hours cost €9.13. One ready VM per region for a 730-hour month would cost about €267 in compute alone at that rate. Test whether the first arena can share each regional host while keeping admission responsive. This could cover the first match without a permanently idle VM. [OVHcloud compute prices](https://www.ovhcloud.com/fr/public-cloud/prices/) · [Instance billing](https://docs.ovhcloud.com/fr/guides/public-cloud/cross-functional/analyze-billing)

## Failure and degraded service

| Failure | Expected player experience and recovery to rehearse |
| --- | --- |
| Global host lost | Autonomous arenas finish their matches. New sign-ins and social actions wait for recovery or for a standby to take over. If assignments use the global database, new reservations also wait. Keep and test an off-host PostgreSQL backup. |
| Regional host lost | Matches on surviving workers continue. A replacement lobby recovers assignments, reconnects returning seats to their existing match and resumes new admissions at a measured rate. An arena co-hosted on the failed machine is lost with it. |
| Arena worker lost | The affected match is interrupted. Define what the group sees, how it returns to the lobby and how the reservation is cleared. Other workers continue. |

A smaller standby for each dedicated host is a budget option. Price the global standby first because its outage affects every region. A PostgreSQL standby needs space for the full database and enough write throughput to follow the primary. Test replication lag, restoration and the sign-in rate a promoted standby sustains. Isolate the previous writer before promotion. Automatic versus manual takeover and tolerable loss of recent writes remain decisions. Regional takeover must also leave exactly one active fleet controller.

## Evidence needed for the opening decision

| Question | Trial |
| --- | --- |
| Can the global host absorb a launch spike? | Target **5,000 complete authentications/s** on one host. The budget example is a Ryzen 9 9900X, 12 physical cores, 64 GB RAM and two 512 GB NVMe drives. At a 60% CPU allowance the budget is 1.44 ms of CPU per sign-in, API and PostgreSQL combined. Exercise fresh HTTPS connections, new accounts, returning profiles and background social requests. Measure completed requests, errors, queue growth, tail latency and external platform quotas. [Reference host](https://eco.ovhcloud.com/fr/rise/rise-m/) |
| What does one region buy? | Run representative 4v4 matches with bots and busy robot volleys. Compare eight devices with two four-seat couches. Increase concurrent arenas until tick deadlines, memory or network capacity limit the host. Measure cold-start time, wait for an available arena and cost per thousand player-hours. |
| Can a group survive an interruption? | Cut the regional lobby during reservation while another match is playing. Verify one reservation after retry and continuity for the unaffected match. Repeat with the smaller standby and a surge of reconnecting players. Restore the global database on another host. |
| Can the store builds open independently? | Start offline, open Réunion, invite across stores and regions, finish a two-household match, open public matchmaking, then close new admissions while a match finishes. Repeat on each approved platform with per-seat permissions. |

The accepted local Unreal build has a tested Ubuntu referee and eight network connections. Hosted density, worldwide sign-in throughput, four-region coverage and recovery times still need measurements on the chosen machines. The gameplay protocol and its existing measurements have their own maintained references. [Arena-178 evidence](../releases/arena-178-handover.md#what-the-tests-established) · [Netcode](../development-manual.md#how-the-current-netcode-works) · [Network trials](../contracts/verification.md#reproducing-the-foreground-network-investigation) · [Capacity tests](../contracts/verification.md#load-and-release)
