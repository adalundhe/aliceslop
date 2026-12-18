import OrraKit

extension Property {
    /// Gives the property of a setting what is known of its key. Every place that shows a setting gives it this,
    /// and so shows the same:
    /// - its range and whether it is a whole number, from the loader that reads it, or for a text the words it
    ///   may be;
    /// - its tooltip: the guide's sentence, the key with its limits and the rules that tie it to others, and then
    ///   where its value comes from;
    /// - its notes: that the guides say nothing reads it, and that a guide is out of date about it.
    ///
    /// `comment` is what the declaration says of it, for a key the guides say nothing of.
    mutating func take(_ about: ConfigKeyKnowledge?, key: String, comment: String = "", origin: String = "") {
        guard let about else {
            help = [comment, key, origin].filter { !$0.isEmpty }.joined(separator: "\n")
            return
        }
        switch kind {
        case .number(_, let integer):
            kind = .number(range: about.span, integer: about.loader?.isWhole ?? integer)
        case .text where value.stringValue.map(about.words.contains) == true:
            // A closed list of words is a menu: a word the loader does not know stops the launch. Where the value set
            // is not on the list it stays a field, so that it can be seen and put right.
            kind = .choice(about.words)
            titles = Dictionary(about.words.map { ($0, Property.name($0).label) }, uniquingKeysWith: { first, _ in first })
        default:
            break
        }
        help = about.explanation(comment: comment, origin: origin)
        notes = about.marks
    }
}

extension ConfigKeyKnowledge {
    /// The nearest value the loader accepts, for one that was dragged or typed: a value outside its limits would
    /// stop the next launch.
    func kept(_ value: JSON) -> JSON {
        guard loader != nil, let number = value.doubleValue else { return value }
        let near = allowed(number)
        return loader?.isWhole == true ? Int(exactly: near).map { JSON($0) } ?? JSON(near) : JSON(near)
    }
}
