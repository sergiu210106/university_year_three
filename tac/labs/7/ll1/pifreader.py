from .ll1_parser import Token


class PIFReader:

    def __init__(self, filename):
        self.filename = filename

    def read(self):
        entries = []
        header_found = False

        with open(self.filename, "r", encoding="utf-8") as file:
            for line_number, line in enumerate(file, 1):
                line = line.strip()

                if not line:
                    continue

                if line.startswith("CUVANT"):
                    header_found = True
                    continue

                if not header_found:
                    continue

                parts = [part.strip() for part in line.split("|")]

                if len(parts) != 3:
                    raise ValueError(
                        f"Linie invalida in {self.filename} la linia {line_number}: {line}"
                    )

                word, st_position, code = parts

                entries.append({
                    "word": word,
                    "st_position": None if st_position == "-" else int(st_position),
                    "code": int(code)
                })

        if not header_found:
            raise ValueError(f"Nu a fost gasit antetul PIF in {self.filename}.")

        return entries

    def tokens(self):
        return [Token(self._terminal(entry), entry["word"]) for entry in self.read()]

    @staticmethod
    def _terminal(entry):
        word = entry["word"]

        if entry["st_position"] is None:
            return word
        if word.startswith('"'):
            return "STRING"
        if word.isdigit():
            return "NUMBER"
        return "IDENTIFIER"
