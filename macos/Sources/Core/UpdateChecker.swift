import Foundation

struct SemVer: Comparable, Equatable {
    let major: Int
    let minor: Int
    let patch: Int
    let prerelease: String

    static func normalize(_ raw: String) -> String {
        var s = raw.trimmingCharacters(in: .whitespacesAndNewlines)
        if s.hasPrefix("v") || s.hasPrefix("V") {
            s.removeFirst()
        }
        return s
    }

    static func parse(_ raw: String) -> SemVer? {
        var s = normalize(raw)
        guard !s.isEmpty else { return nil }
        if let plusIdx = s.firstIndex(of: "+") {
            s = String(s[..<plusIdx])
        }
        let core: String
        let pre: String
        if let dashIdx = s.firstIndex(of: "-") {
            core = String(s[..<dashIdx])
            pre = String(s[s.index(after: dashIdx)...])
            guard !pre.isEmpty else { return nil }
        } else {
            core = s
            pre = ""
        }

        let parts = core.split(separator: ".", omittingEmptySubsequences: false)
        guard parts.count == 2 || parts.count == 3 else { return nil }
        guard let major = parseNonNegativeInt(parts[0]),
              let minor = parseNonNegativeInt(parts[1]) else { return nil }
        let patch: Int
        if parts.count == 3 {
            guard let p = parseNonNegativeInt(parts[2]) else { return nil }
            patch = p
        } else {
            patch = 0
        }
        return SemVer(major: major, minor: minor, patch: patch, prerelease: pre)
    }

    private static func parseNonNegativeInt(_ s: Substring) -> Int? {
        guard !s.isEmpty, s.count <= 9, s.allSatisfy({ $0 >= "0" && $0 <= "9" }) else { return nil }
        return Int(s)
    }

    static func < (lhs: SemVer, rhs: SemVer) -> Bool {
        if lhs.major != rhs.major { return lhs.major < rhs.major }
        if lhs.minor != rhs.minor { return lhs.minor < rhs.minor }
        if lhs.patch != rhs.patch { return lhs.patch < rhs.patch }

        let lPre = !lhs.prerelease.isEmpty
        let rPre = !rhs.prerelease.isEmpty
        if !lPre && !rPre { return false }
        if !lPre && rPre { return false } // 1.2.2 > 1.2.2-beta.1
        if lPre && !rPre { return true }  // 1.2.2-beta.1 < 1.2.2

        let lp = lhs.prerelease.split(separator: ".", omittingEmptySubsequences: false)
        let rp = rhs.prerelease.split(separator: ".", omittingEmptySubsequences: false)
        for i in 0..<min(lp.count, rp.count) {
            if lp[i] == rp[i] { continue }
            let lNum = parseNonNegativeInt(lp[i])
            let rNum = parseNonNegativeInt(rp[i])
            if let li = lNum, let ri = rNum { return li < ri }
            if (lNum != nil) != (rNum != nil) { return lNum != nil }
            return lp[i] < rp[i]
        }
        return lp.count < rp.count
    }

    static func isNewer(current: String, candidate: String) -> Bool {
        guard let cur = parse(current), let cand = parse(candidate) else { return false }
        return cand > cur
    }
}

enum UpdateCheckStatus: Equatable {
    case idle
    case checking
    case upToDate
    case available
    case failed
}

struct GitHubReleaseInfo: Equatable {
    let tagName: String
    let version: String
    let htmlUrl: String
    let name: String
    let prerelease: Bool
    let draft: Bool
}

enum UpdateChecker {
    static let latestReleaseApiURL = URL(string: "https://api.github.com/repos/lingjiameng/MiMonitorTool/releases/latest")!
    static let releasesPageURL = URL(string: "https://github.com/lingjiameng/MiMonitorTool/releases")!

    private struct RawRelease: Decodable {
        let tag_name: String?
        let html_url: String?
        let name: String?
        let prerelease: Bool?
        let draft: Bool?
    }

    static func parseReleaseJSON(_ data: Data) -> GitHubReleaseInfo? {
        guard let raw = try? JSONDecoder().decode(RawRelease.self, from: data),
              let tag = raw.tag_name, !tag.isEmpty else { return nil }
        let version = SemVer.normalize(tag)
        guard SemVer.parse(version) != nil else { return nil }
        let url = (raw.html_url?.isEmpty == false) ? raw.html_url! : releasesPageURL.absoluteString
        return GitHubReleaseInfo(
            tagName: tag,
            version: version,
            htmlUrl: url,
            name: raw.name ?? "",
            prerelease: raw.prerelease ?? false,
            draft: raw.draft ?? false
        )
    }

    static func fetchLatestRelease(currentVersion: String) async -> Result<GitHubReleaseInfo, Error> {
        var req = URLRequest(url: latestReleaseApiURL, cachePolicy: .reloadIgnoringLocalCacheData, timeoutInterval: 6.0)
        req.httpMethod = "GET"
        req.setValue("GProControl/\(currentVersion)", forHTTPHeaderField: "User-Agent")
        req.setValue("application/vnd.github+json", forHTTPHeaderField: "Accept")
        req.setValue("2022-11-28", forHTTPHeaderField: "X-GitHub-Api-Version")

        let cfg = URLSessionConfiguration.ephemeral
        cfg.timeoutIntervalForRequest = 6.0
        cfg.timeoutIntervalForResource = 8.0
        let session = URLSession(configuration: cfg)
        defer { session.finishTasksAndInvalidate() }

        do {
            let (data, response) = try await session.data(for: req)
            guard let http = response as? HTTPURLResponse else {
                return .failure(NSError(domain: "UpdateChecker", code: -1, userInfo: [NSLocalizedDescriptionKey: "无效的网络响应"]))
            }
            if http.statusCode == 403 {
                return .failure(NSError(domain: "UpdateChecker", code: 403, userInfo: [NSLocalizedDescriptionKey: "GitHub 请求频率受限，请稍后再试"]))
            }
            guard http.statusCode == 200 else {
                return .failure(NSError(domain: "UpdateChecker", code: http.statusCode, userInfo: [NSLocalizedDescriptionKey: "获取版本信息失败 (HTTP \(http.statusCode))"]))
            }
            guard let release = parseReleaseJSON(data) else {
                return .failure(NSError(domain: "UpdateChecker", code: -2, userInfo: [NSLocalizedDescriptionKey: "解析版本信息失败"]))
            }
            return .success(release)
        } catch {
            return .failure(NSError(domain: "UpdateChecker", code: -3, userInfo: [NSLocalizedDescriptionKey: "网络请求超时或失败"]))
        }
    }
}
