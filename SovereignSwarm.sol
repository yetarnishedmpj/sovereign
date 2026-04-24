// SPDX-License-Identifier: MIT
pragma solidity ^0.8.0;

contract SovereignSwarm {
    struct Package {
        address sender;
        address currentCarrier;
        uint256 totalFee;
        uint256 remainingFee;
        uint256 deadline;
        bool delivered;
    }

    uint256 public constant STAKE_AMOUNT = 0.01 ether;
    uint256 public constant PENALTY_AMOUNT = 0.005 ether; // 50% of stake slashed on failure
    uint256 public nextPackageId;
    
    struct Agent {
        bool isRegistered;
        uint256 reputation;
        uint256 stake;
    }

    mapping(uint256 => Package) public packages;
    mapping(address => Agent) public agents;

    event AgentRegistered(address indexed agent, uint256 stake);
    event PackageDeposited(uint256 indexed packageId, address indexed sender, uint256 fee, uint256 deadline);
    event HandoffExecuted(uint256 indexed packageId, address indexed from, address indexed to, uint256 payout);
    event FinalRewardClaimed(uint256 indexed packageId, address indexed finalAgent, uint256 payout);
    event AgentSlashed(address indexed agent, uint256 penaltyAmount, uint256 packageId);
    event PackageRefunded(uint256 indexed packageId, address indexed sender, uint256 refundAmount);

    function registerAgent() external payable {
        require(msg.value >= STAKE_AMOUNT, "Must stake at least 0.01 ETH");
        require(!agents[msg.sender].isRegistered, "Already registered");

        agents[msg.sender] = Agent({
            isRegistered: true,
            reputation: 100, // Starting reputation
            stake: msg.value
        });

        emit AgentRegistered(msg.sender, msg.value);
    }

    function depositFunds(uint256 timeToDeliver) external payable returns (uint256) {
        require(msg.value > 0, "Fee must be greater than 0");
        require(timeToDeliver > 0, "Deadline must be in the future");
        
        uint256 packageId = nextPackageId++;
        packages[packageId] = Package({
            sender: msg.sender,
            currentCarrier: address(0), // Assigned to first agent via simulation logic
            totalFee: msg.value,
            remainingFee: msg.value,
            deadline: block.timestamp + timeToDeliver,
            delivered: false
        });

        emit PackageDeposited(packageId, msg.sender, msg.value, packages[packageId].deadline);
        return packageId;
    }

    function setInitialCarrier(uint256 packageId, address initialCarrier) external {
        require(packages[packageId].currentCarrier == address(0), "Carrier already set");
        packages[packageId].currentCarrier = initialCarrier;
    }

    function executeHandoff(uint256 packageId, address agentA, address agentB) external {
        Package storage pkg = packages[packageId];
        require(!pkg.delivered, "Already delivered");
        require(block.timestamp <= pkg.deadline, "Delivery deadline passed");
        require(pkg.currentCarrier == agentA, "AgentA is not the current carrier");
        
        uint256 payout = (pkg.totalFee * 20) / 100;
        require(pkg.remainingFee >= payout, "Insufficient remaining fee");

        pkg.remainingFee -= payout;
        pkg.currentCarrier = agentB;
        
        // Increase reputation for successful handoff
        agents[agentA].reputation += 5;

        payable(agentA).transfer(payout);

        emit HandoffExecuted(packageId, agentA, agentB, payout);
    }

    function claimFinalReward(uint256 packageId) external {
        Package storage pkg = packages[packageId];
        require(!pkg.delivered, "Already delivered");
        require(block.timestamp <= pkg.deadline, "Delivery deadline passed");
        require(pkg.currentCarrier == msg.sender, "Only current carrier can claim");
        
        pkg.delivered = true;
        uint256 finalPayout = pkg.remainingFee;
        pkg.remainingFee = 0;

        // Major reputation boost for final delivery
        agents[msg.sender].reputation += 15;

        payable(msg.sender).transfer(finalPayout);

        emit FinalRewardClaimed(packageId, msg.sender, finalPayout);
    }

    function reportLostPackage(uint256 packageId) external {
        Package storage pkg = packages[packageId];
        require(!pkg.delivered, "Package was already delivered");
        require(block.timestamp > pkg.deadline, "Deadline has not passed yet");
        
        address rogueAgent = pkg.currentCarrier;
        require(rogueAgent != address(0), "Package has no carrier");

        // Slash the agent's stake and reputation
        if (agents[rogueAgent].stake >= PENALTY_AMOUNT) {
            agents[rogueAgent].stake -= PENALTY_AMOUNT;
        } else {
            agents[rogueAgent].stake = 0;
        }
        
        if (agents[rogueAgent].reputation >= 50) {
            agents[rogueAgent].reputation -= 50;
        } else {
            agents[rogueAgent].reputation = 0;
        }

        // Mark as "delivered" to prevent re-entrancy/double slashing, even though it failed
        pkg.delivered = true;
        
        uint256 refundAmount = pkg.remainingFee;
        pkg.remainingFee = 0;

        // Refund the sender
        payable(pkg.sender).transfer(refundAmount);

        emit AgentSlashed(rogueAgent, PENALTY_AMOUNT, packageId);
        emit PackageRefunded(packageId, pkg.sender, refundAmount);
    }
}
