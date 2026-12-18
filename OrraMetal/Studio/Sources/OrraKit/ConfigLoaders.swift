import Foundation

/// Reads config loaders out of C++ source, as text.
public enum ConfigLoaders {
    /// Every config struct a header defines a loader for, with each key the loader reads: its kind, its least
    /// and greatest value, whether it must be a power of two, the words it may be, the member it is read into,
    /// and the cross-field rules the loader checks. Also the places where the header says which module path a
    /// struct is loaded under, and whatever could not be read.
    ///
    /// The reading follows the source's shape and nothing more. It follows a reader into the function it is
    /// handed to (a nested object's, a helper's, a lambda's kept under a name), works out a limit that is a
    /// literal or a constant declared in the same text, and otherwise gives the limit as written. `companion`
    /// is the text of the files beside the header that share its name (`X.h` beside `X.hpp`): constants and
    /// helpers are looked for there too, and nothing in it is reported as the header's own.
    public static func read(header: String, companion: String = "", forms: ConfigReaderForms) -> ConfigLoaderReading {
        guard forms.isComplete else {
            return ConfigLoaderReading(unread: [ConfigUnread(line: 0, what: "the config reader's own declaration was not read, so no loader can be")])
        }
        return LoaderText(header: header, companion: companion, forms: forms).read()
    }

    /// The same for a header in a tree of sources, given a way to their texts by path from the repository's
    /// root. The files beside it that share its name are its companion, and a helper or a constant that none
    /// of them declares is looked for in the files the header includes.
    public static func read(at path: String, forms: ConfigReaderForms, text: (String) -> String?) -> ConfigLoaderReading {
        guard let header = text(path) else { return ConfigLoaderReading(unread: [ConfigUnread(line: 0, what: "the file could not be read")]) }
        let stem = (path as NSString).deletingPathExtension
        let beside = header.contains(forms.reader) ? ["hpp", "h", "inl"].map { stem + "." + $0 }.filter { $0 != path }.compactMap(text) : []
        let reading = read(header: header, companion: beside.joined(separator: "\n"), forms: forms)
        let wanted = reading.wants.compactMap { $0.components(separatedBy: "::").last }
        guard !wanted.isEmpty else { return reading }
        let included = includes(in: header, of: path).filter { $0 != ConfigReaderForms.home }.compactMap(text).filter { other in wanted.contains { other.contains($0) } }
        return included.isEmpty ? reading : read(header: header, companion: (beside + included).joined(separator: "\n"), forms: forms)
    }

    /// The project's own files a header includes. An include is written from the folder that holds the
    /// layers, or from the header's own.
    private static func includes(in text: String, of path: String) -> [String] {
        let top = path.split(separator: "/").first.map { $0 + "/" } ?? ""
        return text.split(separator: "\n").compactMap { raw in
            let line = raw.drop { $0 == " " || $0 == "\t" }
            guard line.hasPrefix("#include \"") else { return nil }
            let name = String(line.dropFirst(10).prefix { $0 != "\"" })
            return name.contains("/") ? top + name : (path as NSString).deletingLastPathComponent + "/" + name
        }
    }

    /// Whether a text can hold a loader or say where a struct is loaded from at all, told from its bytes alone:
    /// it names the reader, one of the calls that load a struct, or a macro with CONFIG in its name.
    static func concerns(_ text: Data, forms: ConfigReaderForms) -> Bool {
        ([forms.reader, "CONFIG"] + forms.loads.keys.map { $0 + "<" }).contains { text.range(of: Data($0.utf8)) != nil }
    }
}
