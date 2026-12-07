import os
import unittest

from ll1.context_free_grammar import ContextFreeGrammar, EPSILON
from ll1.derivation import Derivation
from ll1.first_follow import FirstFollow
from ll1.ll1_parser import LL1Parser, NotLL1Error, Token
from ll1.ll1_table import LL1Table
from parse_sequence import to_tokens
from ll1.pifreader import PIFReader

BASE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def load(name):
    return ContextFreeGrammar.load(os.path.join(BASE, "grammars", name))


class SeminarGrammarTest(unittest.TestCase):
    def setUp(self):
        self.grammar = load("seminar_grammar.txt")
        self.parser = LL1Parser(self.grammar)

    def test_first(self):
        first = self.parser.first_follow.first
        self.assertEqual(first["S"], {"(", "a"})
        self.assertEqual(first["A"], {"+", EPSILON})
        self.assertEqual(first["B"], {"(", "a"})
        self.assertEqual(first["C"], {"*", EPSILON})
        self.assertEqual(first["D"], {"(", "a"})

    def test_follow(self):
        follow = self.parser.first_follow.follow
        self.assertEqual(follow["S"], {EPSILON, ")"})
        self.assertEqual(follow["A"], {EPSILON, ")"})
        self.assertEqual(follow["B"], {"+", EPSILON, ")"})
        self.assertEqual(follow["C"], {"+", EPSILON, ")"})
        self.assertEqual(follow["D"], {"*", "+", EPSILON, ")"})

    def test_table(self):
        table = self.parser.table
        self.assertEqual(table.get("S", "a").number, 1)
        self.assertEqual(table.get("A", "$").number, 3)
        self.assertEqual(table.get("C", "+").number, 6)
        self.assertEqual(table.get("D", "(").number, 7)
        self.assertEqual(table.get("a", "a"), "pop")
        self.assertEqual(table.get("$", "$"), "acc")
        self.assertIsNone(table.get("S", "+"))

    def productions(self, sequence):
        result = self.parser.parse(to_tokens(sequence))
        self.assertTrue(result.accepted)
        return " ".join(map(str, result.productions))

    def test_seminar_sequences(self):
        self.assertEqual(self.productions("a+a"), "1 4 8 6 2 4 8 6 3")
        self.assertEqual(self.productions("a*a+a"), "1 4 8 5 8 6 2 4 8 6 3")
        self.assertEqual(self.productions("a*(a+a)"), "1 4 8 5 7 1 4 8 6 2 4 8 6 3 6 3")

    def test_errors(self):
        for sequence in ["a+", "+a", "a a", "(a", "a)", "", "a+*a"]:
            result = self.parser.parse(to_tokens(sequence))
            self.assertFalse(result.accepted, sequence)
            self.assertIsNotNone(result.error)

    def test_derivation(self):
        result = self.parser.parse(to_tokens("a+a"))
        self.assertEqual(
            Derivation(self.grammar).build(result.productions),
            "S =(1)=> B A =(4)=> D C A =(8)=> a C A =(6)=> a A =(2)=> a + B A "
            "=(4)=> a + D C A =(8)=> a + a C A =(6)=> a + a A =(3)=> a + a",
        )

    def test_tree_table(self):
        tree = self.parser.parse(to_tokens("a+a")).tree
        rows = tree.rows()
        self.assertEqual(len(rows), 15)
        self.assertEqual(rows[0], (1, "S", None, None))
        self.assertEqual(rows[1], (2, "B", 1, 7))
        self.assertEqual(rows[7], (8, "+", 7, 9))

    def test_trace_matches_seminar(self):
        result = self.parser.parse(to_tokens("a+a"), trace=True)
        self.assertEqual(len(result.trace), 14)  # start + 12 moves + acc
        self.assertEqual(result.trace[1].beta, "B A $")


class ConflictTest(unittest.TestCase):
    def test_not_ll1(self):
        grammar = ContextFreeGrammar.parse("S -> a b | a c")
        with self.assertRaises(NotLL1Error):
            LL1Parser(grammar)

    def test_factorized_is_ll1(self):
        grammar = ContextFreeGrammar.parse("S -> a T\nT -> b | c")
        self.assertTrue(LL1Table(grammar, FirstFollow(grammar)).is_ll1())

    def test_left_recursion_is_not_ll1(self):
        grammar = ContextFreeGrammar.parse("E -> E + a | a")
        with self.assertRaises(NotLL1Error):
            LL1Parser(grammar)

    def test_bad_grammar_file(self):
        with self.assertRaises(ValueError):
            ContextFreeGrammar.parse("S a b")


class MiniDslTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.grammar = load("minidsl_grammar.txt")
        cls.parser = LL1Parser(cls.grammar)

    def parse(self, text):
        classes = {"IDENTIFIER", "NUMBER", "STRING"}
        fixed = set(self.grammar.terminals) - classes
        tokens = []
        for word in text.split():
            if word in fixed:
                tokens.append(Token(word, word))
            elif word.isdigit():
                tokens.append(Token("NUMBER", word))
            elif word.startswith('"'):
                tokens.append(Token("STRING", word))
            else:
                tokens.append(Token("IDENTIFIER", word))
        return self.parser.parse(tokens)

    def test_valid_programs(self):
        programs = [
            "INPUT FLOUR 500 , BUTTER 300",
            'IF CHOCOLATE > 200 THEN OUTPUT "Brownie" ELSE OUTPUT "Cake" END',
            "IF a >= 1 AND b != 2 OR c < d THEN OUTPUT a END",
            "PUT beef chunks 500 IN POT ON MEDIUM FOR 120 MINUTES",
            "SET x = 5",
            "SET Ingredients = salami 100 , olive oil 50",
            "FOR object IN Ingredients PUT object IN PAN ON HIGH FOR 10 MINUTES END",
            "DEF Goulash BEGIN OUTPUT x END",
            "",
        ]
        for program in programs:
            result = self.parse(program)
            self.assertTrue(result.accepted, f"{program}: {result.error}")

    def test_invalid_programs(self):
        programs = [
            "INPUT",
            "SET x =",
            "x = 5",
            "DEF Goulash BEGIN OUTPUT x",
            "PUT beef IN POT ON MEDIUM FOR MINUTES",
            "IF a > THEN OUTPUT a END",
            "OUTPUT x y",
            "INPUT a , , b",
        ]
        for program in programs:
            self.assertFalse(self.parse(program).accepted, program)

    def test_pif_file(self):
        path = os.path.join(BASE, "output", "PIF.txt")
        if not os.path.exists(path):
            self.skipTest("PIF.txt not generated (run main.py first)")
        result = self.parser.parse(PIFReader(path).tokens())
        self.assertTrue(result.accepted, result.error)


if __name__ == "__main__":
    unittest.main()
