From researching online (3b1b vid). I have found out that idea is:

- Take the list of all possible word (call this w)
- Calculate the number of bits of information each one might give you
    - To do this we look at out list f (filtered words, starts off f = w)
    - Calculate, "If this word were to be the answer, how would it spread out f"
    - To do that we figur out what color sequence each word in f would land in
    - Count the number of entries in each color sequence
    - We use the entropy formula (probability of each bucket happening is just the number of entries / len(f))
- Guess this word with the most bits of information
- Filter out world list f based on the feedback
- repeat


# Circuit Diagram:

![Circuit](readme-images/WordleSolverCD.png)
