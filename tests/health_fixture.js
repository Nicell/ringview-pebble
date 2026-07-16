function healthFixture(overrides) {
    return Object.assign({
        sleepScore: 80,
        readinessScore: 81,
        activityScore: 82,
        heartRateBpm: 68,
        temperatureTenths: 1,
        steps: 8432,
        stressHighMinutes: 134,
        recoveryHighMinutes: 68,
        stressSummary: 2,
        sleepTotalMinutes: 462,
        sleepAwakeMinutes: 32,
        sleepRemMinutes: 105,
        sleepLightMinutes: 260,
        sleepDeepMinutes: 97,
        readinessHistory: "4B4C4D4E4F5051",
        sleepHistory: "4E505254565358",
        activityHistory: "46484A4C4E5052",
        sleepMinutesHistory: "01C201CE01D801C501E001D401CE",
        heartRateHistory: "000000000000000000000000000000003C3E40424446484A4C4E50525456585A5C5A58565452504E4C4A48464442403E",
        stressHistory: "00640078008C00960086007D0086",
        recoveryHistory: "003C00460050003C0048004F0044",
        updatedAt: 20,
        dataDay: 20260713,
        readinessDay: 20260713,
        sleepDay: 20260713,
        activityDay: 20260713,
        heartRateDay: 20260713,
        stressDay: 20260713,
        sleepDetailDay: 20260713
    }, overrides || {});
}

module.exports = { healthFixture };
